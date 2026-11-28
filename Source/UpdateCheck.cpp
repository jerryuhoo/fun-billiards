#include "UpdateCheck.h"
#include <array>
#include <utility>

namespace rb {
using namespace juce;
namespace {
constexpr auto releaseRepository=FUN_BILLIARDS_RELEASE_REPOSITORY;

std::optional<std::array<int,3>> parseVersion(String version) {
    version=version.trim();
    if(version.startsWithIgnoreCase("v")) version=version.substring(1);
    const auto fields=StringArray::fromTokens(version,".","");
    if(fields.size()<2 || fields.size()>3) return std::nullopt;
    std::array<int,3> parsed{};
    for(int i=0;i<fields.size();++i) {
        const auto& field=fields[i];
        if(field.isEmpty() || field.length()>9 || !field.containsOnly("0123456789")) return std::nullopt;
        parsed[size_t(i)]=field.getIntValue();
    }
    return parsed;
}
}

UpdateCheck::UpdateCheck():Thread("Fun Billiards release check") {}
UpdateCheck::~UpdateCheck() {
    signalThreadShouldExit();
    std::shared_ptr<WebInputStream> stream;
    {
        const ScopedLock guard(lock);
        stream=request;
    }
    if(stream) stream->cancel();
    stopThread(-1);
}
bool UpdateCheck::configured() {return releaseRepository[0]!='\0';}
String UpdateCheck::releasesPage() {return String("https://github.com/")+releaseRepository+"/releases/latest";}
UpdateCheck::Result UpdateCheck::parseRelease(int statusCode,const String& body) {
    if(statusCode==404) return {Status::noRelease,{}};
    if(statusCode!=200) return {Status::unavailable,{}};
    const auto response=JSON::parse(body);
    const auto tag=response.getProperty("tag_name",{}).toString();
    const auto found=parseVersion(tag),current=parseVersion(JucePlugin_VersionString);
    if(!found || !current) return {Status::unavailable,{}};
    return {*found>*current?Status::available:Status::current,tag};
}
bool UpdateCheck::start() {
    if(!configured() || isThreadRunning()) return false;
    {
        const ScopedLock guard(lock);
        result.reset();
    }
    return startThread();
}
std::optional<UpdateCheck::Result> UpdateCheck::takeResult() {
    const ScopedLock guard(lock);
    return std::exchange(result,std::nullopt);
}
void UpdateCheck::run() {
    auto stream=std::make_shared<WebInputStream>(
        URL(String("https://api.github.com/repos/")+releaseRepository+"/releases/latest"),false);
    stream->withConnectionTimeout(5000).withNumRedirectsToFollow(1)
        .withExtraHeaders("Accept: application/vnd.github+json\r\nUser-Agent: Fun-Billiards\r\n");
    {
        const ScopedLock guard(lock);
        if(threadShouldExit()) return;
        request=stream;
    }
    Result response{Status::unavailable,{}};
    if(stream->connect(nullptr) && !threadShouldExit()) {
        const auto status=stream->getStatusCode();
        MemoryOutputStream body;
        constexpr int maxResponseBytes=1024*1024;
        if(status!=200 || body.writeFromInputStream(*stream,maxResponseBytes+1)<=maxResponseBytes)
            response=parseRelease(status,body.toUTF8());
    }
    const ScopedLock guard(lock);
    request.reset();
    if(!threadShouldExit()) result=std::move(response);
}
}
