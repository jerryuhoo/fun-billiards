#pragma once

#include <juce_core/juce_core.h>
#include <optional>

namespace rb {
class UpdateCheck final : private juce::Thread {
public:
    enum class Status { current, available, noRelease, unavailable };
    struct Result {
        Status status;
        juce::String version;
    };

    UpdateCheck();
    ~UpdateCheck() override;
    static bool configured();
    static juce::String releasesPage();
    static Result parseRelease(int statusCode,const juce::String& body);
    bool start();
    std::optional<Result> takeResult();

private:
    void run() override;
    juce::CriticalSection lock;
    std::shared_ptr<juce::WebInputStream> request;
    std::optional<Result> result;
};
}
