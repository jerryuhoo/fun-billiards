#include "Plugin.h"
#include "Editor.h"
#include "SelectiveDice.h"
#include "CaptureStart.h"
#include "LanePresets.h"
#include <cstring>
#include <functional>
#include <limits>
#include <sstream>
#include <locale>

namespace rb {
using namespace juce;
namespace {
constexpr double hostTempoThreshold=.01;
constexpr double maxSampleRate=384000.;
constexpr double maxTakeRate=192000.;
constexpr int sampleSeconds=3;
constexpr int rackBreakSeconds=20; // Includes cue travel and the longest rendered FX tail.
// Six quarter notes per dotted whole step at 30 BPM, plus legacy rack/FX tails.
constexpr int breakTakeSeconds=maxLaneSteps*6*2+rackBreakSeconds;
constexpr int sampleHeaderBytes=16;
constexpr size_t sampleCodecBlockFrames=4096;
constexpr auto sampleAssetsTag="SAMPLE_ASSETS";
constexpr auto breakTakeTag="BREAK_TAKE";
constexpr auto breakRackTag="BREAK_RACK";
constexpr auto breakEndId="lanebreakend";
constexpr int breakPreviewSlot=types+drumRows;
constexpr int firstTakePreviewSlot=breakPreviewSlot+1;

using CancelSampleRead=std::function<bool()>;
String encodeSample(const Sample& sample,const CancelSampleRead& cancelled={}) {
    MemoryOutputStream packed;
    {
        GZIPCompressorOutputStream compressor(packed,1);
        // Keep the existing little-endian header and separate float channels. A long
        // Break need not be duplicated in a second, uncompressed memory stream.
        if(!compressor.writeDouble(sample.rate) || !compressor.writeInt(int(sample.left.size())) ||
           !compressor.writeInt(sample.right.empty()?1:2)) return {};
        const auto writeChannel=[&](const std::vector<float>& channel) {
            for(size_t offset=0;offset<channel.size();offset+=sampleCodecBlockFrames) {
                if(cancelled && cancelled()) return false;
                const auto count=std::min(sampleCodecBlockFrames,channel.size()-offset);
                const auto* source=channel.data()+offset;
#if JUCE_BIG_ENDIAN
                std::array<uint32_t,sampleCodecBlockFrames> words;
                std::memcpy(words.data(),source,count*sizeof(float));
                for(size_t i=0;i<count;++i) words[i]=ByteOrder::swap(words[i]);
                if(!compressor.write(words.data(),count*sizeof(float))) return false;
#else
                if(!compressor.write(source,count*sizeof(float))) return false;
#endif
            }
            return true;
        };
        if(!writeChannel(sample.left) || !writeChannel(sample.right)) return {};
    }
    if(!cancelled) return Base64::toBase64(packed.getData(),packed.getDataSize());
    const auto size=packed.getDataSize();
    MemoryOutputStream encoded((size+2)/3*4);
    const auto* bytes=static_cast<const char*>(packed.getData());
    constexpr size_t chunk=3*16384; // A multiple of three; only the final block may add Base64 padding.
    for(size_t offset=0;offset<size;offset+=chunk) {
        if(cancelled() || !Base64::convertToBase64(encoded,bytes+offset,std::min(chunk,size-offset))) return {};
    }
    return cancelled()?String{}:encoded.toString();
}
Ref decodeSample(const String& encoded,int seconds=sampleSeconds,double maxRate=maxSampleRate) {
    const auto maxBytes=sampleHeaderBytes+int64(seconds)*int64(maxRate)*2*int64(sizeof(float));
    // Allow zlib's small worst-case expansion as well as Base64 padding.
    const auto maxPackedBytes=maxBytes+maxBytes/100+1024;
    const auto encodedBytes=encoded.getNumBytesAsUTF8();
    if(encodedBytes==0 || encodedBytes>size_t((maxPackedBytes+2)/3*4)) return {};
    MemoryOutputStream packed(encodedBytes/4*3);
    if(!Base64::convertFromBase64(packed,encoded)) return {};
    MemoryInputStream input(packed.getData(),packed.getDataSize(),false);
    GZIPDecompressorInputStream inflater(input);
    std::array<char,sampleHeaderBytes> header;
    if(inflater.read(header.data(),sampleHeaderBytes)!=sampleHeaderBytes) return {};
    MemoryInputStream data(header.data(),header.size(),false);
    const auto rate=data.readDouble();
    const auto frames=data.readInt(), channels=data.readInt();
    if(!std::isfinite(rate) || rate<8000. || rate>maxRate || frames<2 || frames>rate*seconds ||
       (channels!=1 && channels!=2)) return {};
    auto sample=std::make_shared<Sample>();
    sample->rate=rate;
    auto readChannel=[&](std::vector<float>& channel) {
        std::array<float,sampleCodecBlockFrames> block;
        for(size_t offset=0;offset<size_t(frames);offset+=sampleCodecBlockFrames) {
            const auto count=std::min(sampleCodecBlockFrames,size_t(frames)-offset);
            const auto bytes=int(count*sizeof(float));
            if(inflater.read(block.data(),bytes)!=bytes) return false;
#if JUCE_BIG_ENDIAN
            for(size_t i=0;i<count;++i) {
                uint32_t bits;
                std::memcpy(&bits,&block[i],sizeof(bits));
                bits=ByteOrder::swap(bits);
                std::memcpy(&block[i],&bits,sizeof(bits));
            }
#endif
            if(std::any_of(block.begin(),block.begin()+count,[](float value) {
                return !std::isfinite(value) || std::abs(value)>1.f;
            })) return false;
            if(channel.empty()) channel.reserve(size_t(frames));
            channel.insert(channel.end(),block.begin(),block.begin()+count);
        }
        return true;
    };
    if(!readChannel(sample->left) || (channels==2 && !readChannel(sample->right))) return {};
    char extra;
    if(inflater.read(&extra,1)!=0 || !inflater.isExhausted()) return {};
    return sample;
}
// For Break Takes the entire source is required. Ordinary sample imports still read just
// their initial excerpt. A non-null tooLong asks for strict length and reports that failure.
std::optional<SampleAssignment> readSampleFile(const File& file,int seconds=sampleSeconds,double maxRate=maxSampleRate,
                                               bool* tooLong=nullptr,const CancelSampleRead& cancelled={}) {
    if(tooLong) *tooLong=false;
    if(cancelled && cancelled()) return std::nullopt;
    if(file==File{}) return SampleAssignment{};
    AudioFormatManager formats;formats.registerBasicFormats();
    std::unique_ptr<AudioFormatReader> reader(formats.createReaderFor(file));
    if(!reader || !std::isfinite(reader->sampleRate) || reader->sampleRate<8000. ||
       reader->sampleRate>maxRate || reader->lengthInSamples<2 || reader->numChannels==0) return std::nullopt;
    const auto frameLimit=int64(reader->sampleRate*seconds);
    if(tooLong && reader->lengthInSamples>frameLimit) {
        *tooLong=true;
        return std::nullopt;
    }
    const auto frames=int(std::min(reader->lengthInSamples,frameLimit));
    const auto channels=int(std::min(2u,reader->numChannels));
    auto sample=std::make_shared<Sample>();
    sample->rate=reader->sampleRate;
    sample->left.resize(size_t(frames));
    if(channels==2) sample->right.resize(size_t(frames));
    // Let JUCE convert directly into the retained channels, not a full temporary buffer.
    float* destinations[]{sample->left.data(),channels==2?sample->right.data():nullptr};
    AudioBuffer<float> buffer(destinations,channels,frames);
    if(cancelled) {
        for(int offset=0;offset<frames;) {
            const auto chunk=std::min(65536,frames-offset);
            if(cancelled() || !reader->read(&buffer,offset,chunk,offset,true,channels==2)) return std::nullopt;
            offset+=chunk;
        }
    } else if(!reader->read(&buffer,0,frames,0,true,channels==2)) return std::nullopt;
    auto sanitise=[](std::vector<float>& channel) {
        for(auto& value:channel) value=std::isfinite(value)?std::clamp(value,-1.f,1.f):0.f;
    };
    sanitise(sample->left);sanitise(sample->right);
    if(cancelled && cancelled()) return std::nullopt;
    auto encoded=encodeSample(*sample,cancelled);
    const auto encodedBytes=encoded.getNumBytesAsUTF8();
    if(encodedBytes==0) return std::nullopt;
    return SampleAssignment{std::move(sample),file.getFileName(),std::move(encoded),encodedBytes};
}
struct PreparedBreakTake {SampleAssignment sample; BreakWave wave; String error;};
PreparedBreakTake readCapturedBreakTake(const File& file,int captureId,const CancelSampleRead& cancelled={}) {
    try {
        bool tooLong=false;
        auto sample=readSampleFile(file,breakTakeSeconds,maxTakeRate,&tooLong,cancelled);
        if(!sample || !sample->audio)
            return {{},{},tooLong?"Break Take is longer than the "+String(breakTakeSeconds)+"-second source limit."
                                 :String("Could not read the selected Break Take.")};
        sample->name="Take "+String(captureId).paddedLeft('0',2);
        if(cancelled && cancelled()) return {};
        const auto& audio=*sample->audio;
        auto wave=measureBreakWave(audio.left,audio.right,0,audio.rate);
        return {std::move(*sample),wave,{}};
    } catch(const std::bad_alloc&) {
        return {{},{},"Not enough memory to load this Break Take."};
    }
}
constexpr auto breakTakeStorageError="The Break Take and user samples exceed the project storage limit.";
bool canEmbedBreakTake(const SampleAssignment& take,const SampleAssignments& samples,
                       const SampleAssignment* replace=nullptr,const SampleAssignment* replacement=nullptr) {
    if(!take.audio) return true;
    auto bytes=take.encodedBytes;
    const auto add=[&](const SampleAssignment& slot) {
        bytes+=(&slot==replace?*replacement:slot).encodedBytes;
    };
    for(const auto& row:samples.materials) for(const auto& slot:row.samples) add(slot);
    for(const auto& slot:samples.drums) add(slot);
    // Asset data are Base64 (never XML-escaped). Reserve room for parameter XML,
    // names, tags and the host-state wrapper, without increasing the existing cap.
    return bytes<=size_t(Processor::maxPresetBytes)-1024*1024;
}
void appendSamples(XmlElement& root,const SampleAssignments& samples) {
    auto* assets=root.createNewChildElement(sampleAssetsTag);
    assets->setAttribute("version",2);
    const auto write=[&](const SampleAssignment& sample,int index,int variant) {
        if(!sample.audio) return;
        auto* slot=assets->createNewChildElement("SAMPLE");
        slot->setAttribute("slot",index);
        if(variant>=0) slot->setAttribute("variant",variant);
        slot->setAttribute("name",sample.name);
        slot->setAttribute("data",sample.encoded);
    };
    for(int i=0;i<types;++i) {
        const auto& row=samples.materials[size_t(i)];
        assets->setAttribute("selected"+String(i),row.selected);
        for(int slot=0;slot<materialSlotCount;++slot) write(row.samples[size_t(slot)],i,slot);
    }
    for(int row=0;row<drumRows;++row) write(samples.drums[size_t(row)],types+row,-1);
}
std::optional<SampleAssignments> readSamples(const XmlElement& assets) {
    const auto version=assets.getIntAttribute("version");
    if(version!=1 && version!=2) return std::nullopt;
    SampleAssignments samples;
    if(version==2) for(int i=0;i<types;++i) {
        const auto value=assets.getIntAttribute("selected"+String(i),-1);
        if(value< -1 || value>=materialSlotCount) return std::nullopt;
        samples.materials[size_t(i)].selected=value;
    }
    for(const auto* slot:assets.getChildIterator()) {
        const int index=slot->getIntAttribute("slot",-1);
        if(!slot->hasTagName("SAMPLE") || index<0 || index>=types+drumRows) return std::nullopt;
        const auto variant=version==1?factorySampleCount:slot->getIntAttribute("variant",-1);
        if(index<types && (variant<0 || variant>=materialSlotCount)) return std::nullopt;
        auto& sample=index<types?samples.materials[size_t(index)].samples[size_t(variant)]:
                                  samples.drums[size_t(index-types)];
        if(sample.audio) return std::nullopt;
        auto encoded=slot->getStringAttribute("data");
        auto audio=decodeSample(encoded);
        if(!audio) return std::nullopt;
        const auto encodedBytes=encoded.getNumBytesAsUTF8();
        sample={std::move(audio),slot->getStringAttribute("name","Custom sample").substring(0,255),
                std::move(encoded),encodedBytes};
        if(version==1 && index<types) samples.materials[size_t(index)].selected=variant;
    }
    return samples;
}
void appendBreakTake(XmlElement& root,const SampleAssignment& take) {
    if(!take.audio) return;
    auto* asset=root.createNewChildElement(breakTakeTag);
    asset->setAttribute("name",take.name);
    asset->setAttribute("data",take.encoded);
}
std::optional<SampleAssignment> readBreakTake(const XmlElement& root,BreakWave& wave) {
    auto* asset=root.getChildByName(breakTakeTag);
    if(!asset) return SampleAssignment{};
    auto encoded=asset->getStringAttribute("data");
    auto audio=decodeSample(encoded,breakTakeSeconds,maxTakeRate);
    if(!audio) return std::nullopt;
    wave=measureBreakWave(audio->left,audio->right,0,audio->rate);
    const auto encodedBytes=encoded.getNumBytesAsUTF8();
    return SampleAssignment{std::move(audio),asset->getStringAttribute("name","Take").substring(0,255),
                            std::move(encoded),encodedBytes};
}
void appendRackBreak(XmlElement& root,const StoredRackBreak& stored) {
    if(!stored.rack) return;
    const auto& rack=*stored.rack;
    const auto& p=rack.recipe;
    auto* asset=root.createNewChildElement(breakRackTag);
    asset->setAttribute("data",stored.encoded);
    asset->setAttribute("seed",String(uint64(p.seed)));
    asset->setAttribute("bpm",std::clamp(p.bpm,30.,320.));asset->setAttribute("sync",int(p.sync));
    asset->setAttribute("speed",p.speed);asset->setAttribute("elasticity",p.elasticity);
    asset->setAttribute("balls",p.rack.balls);asset->setAttribute("friction",p.rack.friction);
    StringArray ballMaterials;
    for(const auto material:p.rack.ballMaterials) ballMaterials.add(String(material));
    asset->setAttribute("ballMaterials",ballMaterials.joinIntoString(","));
    asset->setAttribute("prism",int(p.fill.prism));asset->setAttribute("pocket",int(p.fill.pocket));
    asset->setAttribute("materials",int(rack.materials));asset->setAttribute("hits",int(rack.audibleHits));
    StringArray frameList;
    for(const auto frame:rack.impactFrames) frameList.add(String(frame));
    asset->setAttribute("frames",frameList.joinIntoString(","));
    for(const auto& visual:rack.visuals) {
        auto* mark=asset->createNewChildElement("V");
        mark->setAttribute("t",visual.t);mark->setAttribute("life",visual.life);
        mark->setAttribute("x",visual.p.x);mark->setAttribute("y",visual.p.y);
        mark->setAttribute("shape",int(visual.shape));mark->setAttribute("material",visual.material);
        mark->setAttribute("strength",double(visual.strength));
    }
}
std::optional<StoredRackBreak> readRackBreak(const XmlElement& root) {
    const auto* asset=root.getChildByName(breakRackTag);
    if(!asset) return StoredRackBreak{};
    auto encoded=asset->getStringAttribute("data");
    auto audio=decodeSample(encoded,rackBreakSeconds,maxTakeRate);
    if(!audio) return std::nullopt;
    auto rack=std::make_shared<RackBreak>();
    rack->audio=std::move(audio);
    auto& p=rack->recipe;
    const auto seed=asset->getStringAttribute("seed").getLargeIntValue();
    const auto mask=asset->getIntAttribute("materials",-1);
    const auto hits=asset->getIntAttribute("hits",-1);
    if(seed<0 || uint64(seed)>std::numeric_limits<uint32_t>::max() || mask<1 || unsigned(mask)>allLaneMaterials ||
       hits<1 || hits>1024) return std::nullopt;
    p.seed=uint32_t(seed);rack->materials=unsigned(mask);rack->audibleHits=size_t(hits);
    const auto inRange=[](double v,double low,double high){return std::isfinite(v)&&v>=low&&v<=high;};
    p.bpm=asset->getDoubleAttribute("bpm");p.sync=asset->getBoolAttribute("sync");
    p.speed=asset->getDoubleAttribute("speed");p.elasticity=asset->getDoubleAttribute("elasticity");
    p.rack.balls=asset->getIntAttribute("balls");p.rack.friction=asset->getDoubleAttribute("friction");
    if(asset->hasAttribute("ballMaterials")) {
        const auto choices=StringArray::fromTokens(asset->getStringAttribute("ballMaterials"),",","");
        if(choices.size()!=rackBallLimit) return std::nullopt;
        for(int i=0;i<rackBallLimit;++i) {
            const auto choice=choices[i].getIntValue();
            if(choice<0 || choice>types || String(choice)!=choices[i]) return std::nullopt;
            p.rack.ballMaterials[size_t(i)]=choice;
        }
    }
    p.fill.prism=asset->getBoolAttribute("prism");p.fill.pocket=asset->getBoolAttribute("pocket");
    if(!inRange(p.bpm,30.,320.) || !inRange(p.speed,.44,2.51) ||
       !inRange(p.elasticity,.41,.95) || !inRange(p.rack.friction,.24,2.51) ||
       p.rack.balls<3 || p.rack.balls>21) return std::nullopt;
    const auto frames=asset->getStringAttribute("frames");
    if(frames.length()>10240 || asset->getNumChildElements()>2048) return std::nullopt;
    if(frames.isNotEmpty()) for(const auto& token:StringArray::fromTokens(frames,",","")) {
        const auto frame=token.getIntValue();
        if(String(frame)!=token || frame<0 || frame>rackBreakSeconds*rack->audio->rate ||
           (!rack->impactFrames.empty() && frame<rack->impactFrames.back())) return std::nullopt;
        rack->impactFrames.push_back(frame);
    }
    for(const auto* mark:asset->getChildIterator()) {
        if(!mark->hasTagName("V")) return std::nullopt;
        const auto t=mark->getDoubleAttribute("t"), life=mark->getDoubleAttribute("life");
        const auto x=mark->getDoubleAttribute("x"), y=mark->getDoubleAttribute("y");
        const auto shape=mark->getIntAttribute("shape"), material=mark->getIntAttribute("material",-1);
        const auto strength=mark->getDoubleAttribute("strength");
        if(!inRange(t,0.,rackBreakSeconds) || !inRange(life,0.,rackBreakSeconds) ||
           !inRange(x,-4.,4.) || !inRange(y,-4.,4.) || !inRange(strength,0.,8.) ||
           shape<0 || shape>2047 || material<0 || material>=types) return std::nullopt;
        rack->visuals.push_back({t,{x,y},unsigned(shape),float(strength),material,life});
    }
    auto recipe=p;
    rack->scene=std::make_shared<Scene>(traceRandomBreak(recipe,rack->materials));
    rack->measureWaveforms();
    return StoredRackBreak{std::move(rack),std::move(encoded)};
}
template<class F> void forEachLanePresetDrumId(F&& f) {
    for(const auto* id:{"drumsenabled","lanemute","drumkit","drumlevel"}) f(id);
    for(auto* id:kDrumIds) f(id);
}
template<class F> void forEachLaneSoundId(F&& f) {
    for(const auto* id:{"lanecount","lanediv","laneswing","lanetone","lanehandoff","palette","palblend","revstyle"}) f(id);
    for(auto* id:kGlitchIds) f(id);
    for(int i=0;i<16;++i) {
        f(kLaneStepIds[i]);f(kLanePitchIds[i]);f(kLaneGainIds[i]);
        f(kLaneFxIds[i]);f(kLaneMixIds[i]);f(kLaneReverseIds[i]);
    }
}
template<class F> void forEachLanePresetId(F&& f) {
    forEachLaneSoundId(f);
    f("lanelocks");f("laneroll");
}
template<class F> void forEachLaneMixerId(F&& f) {
    f(kLaneGroupMixIds[1]);
    for(auto* id:kDrumGroupMixIds) f(id);
    for(const auto& ids:kLaneMaterialMixIds) for(auto* id:ids) f(id);
    for(const auto& ids:kDrumRowMixIds) for(auto* id:ids) f(id);
}
constexpr const char* extraLaneSteps="lanesteps";
constexpr const char* extraLaneDivision="lanedivext";
constexpr const char* extraLaneGridIds[]{extraLaneSteps,extraLaneDivision};
constexpr const char* independentFreeTable="freetablecustom";
// These controls also feed Step Lane or its generated Break. Free Table can
// override them without changing the existing automation or Break recipe.
constexpr const char* sharedTableIds[]{
    "sync","bpm","speed","elastic","pitch","volume","dark","shuffle",
    "revstyle","balls","couple","coupleamt","friction","prism","pocket","keymode","keyroot","keyscale"
};
bool isSharedTableParameter(StringRef id) {
    const auto contains=[id](const auto& ids) {
        return std::any_of(std::begin(ids),std::end(ids),[id](const char* name){return id==StringRef(name);});
    };
    return contains(sharedTableIds)||contains(kGlitchIds)||contains(kRackBallMaterialIds);
}
template<class F> void forEachSharedTableParameter(F&& f) {
    for(const auto* id:sharedTableIds) f(id);
    for(const auto* id:kGlitchIds) f(id);
    for(const auto* id:kRackBallMaterialIds) f(id);
}
String freeTableParameterId(const char* id) {return "freetable_"+String(id);}
template<class Parameter,class... Args>
void addModeParameter(AudioProcessorValueTreeState::ParameterLayout& layout,const char* id,int version,
                      const String& title,const Args&... args) {
    layout.add(std::make_unique<Parameter>(ParameterID{id,version},title,args...));
    if(isSharedTableParameter(id))
        layout.add(std::make_unique<Parameter>(ParameterID{freeTableParameterId(id),12},"Free Table "+title,args...));
}
template<class F> void forEachLiveLaneParameter(F&& f) {
    f("sync");f("bpm");f(breakEndId);f(kLaneFxBypass);
    for(auto* id:extraLaneGridIds) f(id);
    for(auto* id:kBreakSettingIds) f(id);
    forEachLaneSoundId(f);
    forEachLanePresetDrumId(f);
    forEachLaneMixerId(f);
    for(auto* id:kLanePanIds) f(id);
    for(auto* id:kLanePaletteIds) f(id);
    for(auto* id:kLaneRhythmIds) f(id);
}
}
AudioProcessorValueTreeState::ParameterLayout Processor::layout() {
    AudioProcessorValueTreeState::ParameterLayout l;
    auto f=[&](const char* id,const char* title,float a,float b,float step,float value) {
        addModeParameter<AudioParameterFloat>(l,id,1,title,NormalisableRange<float>(a,b,step),value);
    };
    f("angle","Angle",-180,180,1,-21); f("power","Force",.04f,1,.01f,.70f);
    f("speed","Speed",.45f,2.5f,.01f,1.18f); f("elastic","Elasticity",.42f,.94f,.01f,.75f);
    f("pitch","Pitch fall (semitones)",-24,12,.1f,-7);
    f("volume","Volume decay",0,1,.01f,.53f); f("dark","High decay",0,1,.01f,.55f);
    f("bpm","Manual BPM",40,240,1,120);
    using B=AudioParameterBool;
    l.add(std::make_unique<B>(ParameterID{independentFreeTable,12},"Independent Free Table settings",false,
                             AudioParameterBoolAttributes{}.withAutomatable(false)));
    addModeParameter<B>(l,"sync",1,"Sync to tempo",true);
    addModeParameter<B>(l,"shuffle",1,"Shuffle materials",false);
    addModeParameter<B>(l,"stutter",1,"Stutter",false);
    addModeParameter<B>(l,"reverse",1,"Reverse",false);
    addModeParameter<B>(l,"crush",1,"Bit Crush",false);
    addModeParameter<B>(l,"ring",1,"Ring Mod",false);
    l.add(std::make_unique<B>(ParameterID{kLaneFxBypass,14},"Step Lane FX Bypass",false));
    l.add(std::make_unique<B>(ParameterID{kFreeFxBypass,14},"Free Table Glitch Bypass",false));
    f("fxmix","Glitch Mix",0,1,.01f,.78f);
    f("chance","Glitch Chance",0,1,.01f,.80f);
    f("repeats","Stutter Repeats",2,8,1,4);
    f("crushamt","Crush Intensity",0,1,.01f,.66f);
    addModeParameter<AudioParameterFloat>(l,"ringhz",1,"Ring Frequency",
      NormalisableRange<float>(30,3200,1,.47f),360.f);
    addModeParameter<AudioParameterChoice>(l,"fxstep",1,"Repeat Step",
      StringArray{kStepLabels[0],kStepLabels[1],kStepLabels[2],kStepLabels[3],kStepLabels[4]},2);
    l.add(std::make_unique<B>(ParameterID{"breaktable",1},"Break table",true));
    f("balls","Rack balls",3,21,1,15);
    StringArray rackMaterials{"Rack"};
    for(auto* material:names) rackMaterials.add(material);
    for(int i=0;i<rackBallLimit;++i)
        addModeParameter<AudioParameterChoice>(l,kRackBallMaterialIds[i],10,
              "Rack Ball "+String(i+1)+" Material",rackMaterials,0);
    f("coupleamt","Collision effect depth",0,1,.01f,.72f);
    f("friction","Rolling friction",.25f,2.5f,.01f,.69f);
    addModeParameter<AudioParameterChoice>(l,"couple",1,"Ball collision sound",
      StringArray{kCouplingLabels[0],kCouplingLabels[1],kCouplingLabels[2],kCouplingLabels[3]},0);
    l.add(std::make_unique<B>(ParameterID{"fill",1},"Fill to Beat",false));
    l.add(std::make_unique<B>(ParameterID{"accent",1},"Accent shaping",false));
    l.add(std::make_unique<B>(ParameterID{"glass",1},"Glass Suck-In",false));
    addModeParameter<B>(l,"prism",1,"Prism Gate",false);
    addModeParameter<B>(l,"pocket",1,"Capture Pocket",false);
    f("density","Fill hit budget",2,16,1,7);
    l.add(std::make_unique<AudioParameterChoice>(ParameterID{"fillbeats",1},"Fill lead-in",
      StringArray{kFillLabels[0],kFillLabels[1],kFillLabels[2],kFillLabels[3]},1));
    l.add(std::make_unique<B>(ParameterID{"callpocket",1},"Call Your Pocket",false));
    l.add(std::make_unique<B>(ParameterID{kPocketSound,15},"Free Table Pocket Sound",false));
    addModeParameter<B>(l,"keymode",1,"Tune tonal layers",false);
    l.add(std::make_unique<AudioParameterChoice>(ParameterID{"target",1},"Called pocket",
      StringArray{kBagLabels[0],kBagLabels[1],kBagLabels[2]},1));
    l.add(std::make_unique<AudioParameterChoice>(ParameterID{"groove",1},"Groove",
      StringArray{kGrooveLabels[0],kGrooveLabels[1],kGrooveLabels[2],kGrooveLabels[3]},0));
    addModeParameter<AudioParameterChoice>(l,"keyroot",1,"Key root",
      StringArray{"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"},0);
    addModeParameter<AudioParameterChoice>(l,"keyscale",1,"Key scale",
      StringArray{kScaleLabels[0],kScaleLabels[1],kScaleLabels[2],kScaleLabels[3]},0);
    f("groovemix","Groove strength",0,1,.01f,.70f);
    constexpr const char* axesTitles[3][2]={{"Cut pocket X","Cut pocket Y"},{"Ring pocket X","Ring pocket Y"},{"Suck pocket X","Suck pocket Y"}};
    for(int i=0;i<3;++i) {
        f(kBagAxes[i][0],axesTitles[i][0],.028f,float(width-.028),.001f,float(pocketDefaults[size_t(i)].x));
        f(kBagAxes[i][1],axesTitles[i][1],.028f,float(height-.028),.001f,float(pocketDefaults[size_t(i)].y));
    }
    l.add(std::make_unique<AudioParameterChoice>(ParameterID{"palette",1},"Sound palette",
        StringArray{paletteNames[0],paletteNames[1],paletteNames[2],paletteNames[3]},0));
    f("palblend","Hybrid layer",0,1,.01f,float(defaultHybridMix));
    addModeParameter<AudioParameterChoice>(l,"revstyle",1,"Reverse timing",StringArray{"After Hit","Suck-In"},0);
    l.add(std::make_unique<B>(ParameterID{"impactui",1},"Impact visuals",true));
    l.add(std::make_unique<B>(ParameterID{"steplane",1},"Step Lane mode",true));
    l.add(std::make_unique<AudioParameterChoice>(ParameterID{"lanecount",1},"Lane step count",StringArray{"8 Steps","16 Steps"},1));
    l.add(std::make_unique<AudioParameterChoice>(ParameterID{"lanediv",1},"Lane note division",
        StringArray{laneDivisions[0].label,laneDivisions[1].label,laneDivisions[2].label},1));
    // Keep the original parameters and their normalised values stable for saved host automation.
    l.add(std::make_unique<AudioParameterInt>(ParameterID{extraLaneSteps,11},"Grid length override",0,maxLaneSteps,0));
    StringArray divisions{"Follow lane note division"};
    for(size_t i=legacyLaneDivisionCount;i<laneDivisions.size();++i) divisions.add(laneDivisions[i].label);
    l.add(std::make_unique<AudioParameterChoice>(ParameterID{extraLaneDivision,11},"Extended lane note division",divisions,0));
    l.add(std::make_unique<AudioParameterInt>(ParameterID{"lanetone",1},"Lane sample variation",0,65535,0));
    StringArray laneVoices{"Rest"};
    for(auto* name:names) laneVoices.add(name);
    for(auto* name:names) laneVoices.add(String(name)+" Accent");
    f("laneswing","Lane swing",50,75,1,50);
    l.add(std::make_unique<AudioParameterInt>(ParameterID{"lanelocks",1},"Lane lock mask",0,65535,0));
    l.add(std::make_unique<AudioParameterInt>(ParameterID{"lanehandoff",1},"Lane break at step",0,16,0));
    l.add(std::make_unique<AudioParameterInt>(ParameterID{breakEndId,4},"Lane break through step",0,16,0));
    l.add(std::make_unique<AudioParameterInt>(ParameterID{kBreakIn,5},"Break source in (%)",0,99,0));
    l.add(std::make_unique<AudioParameterInt>(ParameterID{kBreakOut,5},"Break source out (%)",1,100,100));
    l.add(std::make_unique<AudioParameterFloat>(ParameterID{kBreakSpeed,5},"Break speed",
                                               NormalisableRange<float>(.25f,4.f,.01f,.5f),1.f));
    l.add(std::make_unique<B>(ParameterID{kBreakReverse,5},"Reverse break",false));
    l.add(std::make_unique<B>(ParameterID{kBreakMute,6},"Mute Break",false));
    l.add(std::make_unique<AudioParameterFloat>(ParameterID{kBreakGain,8},"Break Volume",
                                               NormalisableRange<float>(-36.f,6.f,.1f),0.f));
    l.add(std::make_unique<AudioParameterInt>(ParameterID{kBreakPan,8},"Break Pan",-100,100,0));
    l.add(std::make_unique<AudioParameterChoice>(ParameterID{"laneroll",1},"Dice scope",
        StringArray{"Rhythm + Material","Material Only","Rhythm Only"},0));
    l.add(std::make_unique<AudioParameterChoice>(ParameterID{"exportstart",1},"Export start",
        StringArray{"Keep Grid Start","Trim to First Sound"},0));
    l.add(std::make_unique<B>(ParameterID{"drumsenabled",1},"Drum layer",false));
    l.add(std::make_unique<B>(ParameterID{"lanemute",1},"Mute billiards layer",false));
    StringArray kitNames;for(auto* name:drumKitNames) kitNames.add(name);
    l.add(std::make_unique<AudioParameterChoice>(ParameterID{"drumkit",1},"Drum kit",kitNames,0));
    f("drumlevel","Drum level",0,1,.01f,.82f);
    for(int i=0;i<4;++i)
        l.add(std::make_unique<AudioParameterInt>(ParameterID{kDrumIds[i],1},String("Drum row ")+kDrumLabels[i],0,65535,0));
    const LaneSettings initial;
    for(int i=0;i<16;++i)
        l.add(std::make_unique<AudioParameterChoice>(ParameterID{kLaneStepIds[i],1},"Lane Step "+String(i+1),laneVoices,initial.steps[size_t(i)]));
    for(int i=0;i<16;++i) {
        const auto title="Lane Step "+String(i+1);
        l.add(std::make_unique<AudioParameterInt>(ParameterID{kLanePitchIds[i],1},title+" Pitch",-48,48,0));
        l.add(std::make_unique<AudioParameterFloat>(ParameterID{kLaneGainIds[i],1},title+" Gain",NormalisableRange<float>(-36.f,6.f,.1f),0.f));
        l.add(std::make_unique<AudioParameterInt>(ParameterID{kLaneFxIds[i],1},title+" FX mask",-1,15,-1));
        l.add(std::make_unique<AudioParameterInt>(ParameterID{kLaneMixIds[i],1},title+" Wet mix",-1,100,-1));
        l.add(std::make_unique<AudioParameterInt>(ParameterID{kLaneReverseIds[i],1},title+" Reverse timing",-1,1,-1));
    }
    for(size_t i=0;i<pads.size();++i) {
        const auto label="Target "+String(int(i+1));
        const auto edge=float(pads[i].r+radius);
        const auto& ids=kTargetIds[i];
        l.add(std::make_unique<AudioParameterFloat>(ParameterID{ids[0],2},label+" X",NormalisableRange<float>(edge,float(width)-edge,.001f),float(pads[i].p.x)));
        l.add(std::make_unique<AudioParameterFloat>(ParameterID{ids[1],2},label+" Y",NormalisableRange<float>(edge,float(height)-edge,.001f),float(pads[i].p.y)));
        l.add(std::make_unique<B>(ParameterID{ids[2],2},label+" Pass Through",false));
        l.add(std::make_unique<AudioParameterInt>(ParameterID{ids[3],9},label+" Size",
                                                  kTargetMinSize,kTargetMaxSize,100));
    }
    auto addMixerSwitch=[&](const char* id,const String& title) {
        l.add(std::make_unique<B>(ParameterID{id,3},title,false));
    };
    addMixerSwitch(kLaneGroupMixIds[1],"Solo Step Lane");
    addMixerSwitch(kDrumGroupMixIds[0],"Mute Drum Rack");addMixerSwitch(kDrumGroupMixIds[1],"Solo Drum Rack");
    for(size_t i=0;i<std::size(kLaneMaterialMixIds);++i) {
        addMixerSwitch(kLaneMaterialMixIds[i][0],"Mute "+String(names[i]));
        addMixerSwitch(kLaneMaterialMixIds[i][1],"Solo "+String(names[i]));
    }
    for(size_t i=0;i<std::size(kDrumRowMixIds);++i) {
        addMixerSwitch(kDrumRowMixIds[i][0],"Mute "+String(kDrumLabels[i]));
        addMixerSwitch(kDrumRowMixIds[i][1],"Solo "+String(kDrumLabels[i]));
    }
    for(size_t i=0;i<std::size(kLanePanIds);++i)
        l.add(std::make_unique<AudioParameterInt>(ParameterID{kLanePanIds[i],4},"Lane Step "+String(int(i+1))+" Pan",-100,100,0));
    const StringArray laneBanks{"Rack",paletteNames[0],paletteNames[1],paletteNames[2],paletteNames[3]};
    for(size_t i=0;i<std::size(kLanePaletteIds);++i)
        l.add(std::make_unique<AudioParameterChoice>(ParameterID{kLanePaletteIds[i],7},"Lane Step "+String(int(i+1))+" Sound Bank",laneBanks,0));
    StringArray rhythms;
    for(const auto* pattern:laneRhythmLabels) rhythms.add(pattern);
    for(size_t i=0;i<std::size(kLaneRhythmIds);++i)
        l.add(std::make_unique<AudioParameterChoice>(ParameterID{kLaneRhythmIds[i],13},"Lane Step "+String(int(i+1))+" Rhythm",rhythms,0));
    return l;
}
Processor::Processor()
  :AudioProcessor(BusesProperties().withOutput("Output",AudioChannelSet::stereo(),true)),
   state(*this,nullptr,"Ricochet",layout()),
   stepLaneEnabled(state.getRawParameterValue("steplane")),
   laneGridParameters{state.getRawParameterValue("lanecount"),state.getRawParameterValue(extraLaneSteps),
       state.getRawParameterValue("lanediv"),state.getRawParameterValue(extraLaneDivision),
       state.getRawParameterValue("laneswing"),state.getRawParameterValue("lanehandoff"),state.getRawParameterValue(breakEndId)},
   breakPreviewParameters{state.getRawParameterValue(kBreakIn),state.getRawParameterValue(kBreakOut),
       state.getRawParameterValue(kBreakSpeed),state.getRawParameterValue(kBreakReverse),
       state.getRawParameterValue(kBreakGain),state.getRawParameterValue(kBreakPan),
       state.getRawParameterValue("sync"),state.getRawParameterValue("bpm")} {
    session=File::getSpecialLocation(File::tempDirectory).getChildFile("FunBilliards-"+Uuid().toString());
    session.createDirectory();
    pool.addJob([this] {bank=makeBank();synthBank=makeAlternateBank(false);textureBank=makeAlternateBank(true);});
    forEachLiveLaneParameter([this](const char* id){state.addParameterListener(id,this);});
    startTimerHz(40);
}
Processor::~Processor() {
    stopTimer();
    forEachLiveLaneParameter([this](const char* id){state.removeParameterListener(id,this);});
    {const ScopedLock lock(meta);invalidateBreakImport();}
    breakImportPool.removeAllJobs(true,-1);
    pool.removeAllJobs(true,-1);
    session.deleteRecursively();
}
std::shared_ptr<const Clip> Processor::latest() const {ScopedLock l(meta); return lastClip;}
std::optional<PlaybackSnapshot> Processor::playbackSnapshot() {
    const SpinLock::ScopedTryLockType lock(audioGate);
    if(!lock.isLocked()) return std::nullopt;
    if(!active || active->playGeneration!=playGeneration.load()) return PlaybackSnapshot{};
    return PlaybackSnapshot{next,playedSamples.load(),laneHostClock.paused};
}
std::vector<Capture> Processor::history() const {ScopedLock l(meta); return captures;}
size_t Processor::takeCount() const {ScopedLock l(meta); return captures.size();}
void Processor::stop() {
    const SpinLock::ScopedLockType lock(audioGate);
    playGeneration.fetch_add(1);
    fadeRemaining=0;
    laneTempoPhaseDelta=0.;
    laneHostClock={};
    samplePreviewGeneration.fetch_add(1);
    previewSample.store(-1);
}
bool Processor::publishPlayback(std::shared_ptr<const Clip> clip,bool replaceLane) {
    std::shared_ptr<const Clip> retired;
    const SpinLock::ScopedLockType lock(audioGate);
    if(clip->playGeneration!=playGeneration.load()) return false;
    if(replaceLane) {
        if(!next || !next->loopSamples || (!active&&!playPending) || stepLaneEnabled->load()<=.5f)
            return false;
        if(active) {
            if(!clip->sync) laneHostClock={};
            if(!queued) {
                retired=std::move(fadingLane);
                fadingLane=next;
                fadeCursor=cursor;
                fadeLength=fadeRemaining=std::max(1,int(hostRate.load()*.005));
                const auto samplesPerBeatRatio=(clip->take.rate/active->take.rate)*
                    (active->take.laneBpm/clip->take.laneBpm);
                const auto oldPhase=std::fmod(cursor,double(active->loopSamples));
                const auto correction=active->sync && clip->sync?
                    laneTempoPhaseDelta*60.*clip->take.rate/clip->take.laneBpm:0.;
                cursor=std::fmod(oldPhase*samplesPerBeatRatio+correction,double(clip->loopSamples));
                if(cursor<0.) cursor+=double(clip->loopSamples);
            } else if(!clip->sync) queued=false;
            laneTempoPhaseDelta=0.;
            next.swap(clip);
            active=next.get();
            audibleClip.store(active->id);
            playedSamples.store(queued?-2:int(cursor));
        } else next.swap(clip);
        return true;
    }
    retired=std::move(fadingLane);
    fadeRemaining=0;
    laneTempoPhaseDelta=0.;
    laneHostClock={};
    next.swap(clip);
    active=nullptr;
    playPending=true;
    playedSamples.store(-1);
    return true;
}
std::shared_ptr<const Clip> Processor::runningLane() {
    const SpinLock::ScopedLockType lock(audioGate);
    if(next && next->loopSamples && next->playGeneration==playGeneration.load() && (active||playPending))
        return next;
    return {};
}
void Processor::parameterChanged(const String&,float) {
    laneEditRevision.fetch_add(1,std::memory_order_relaxed);
}
void Processor::timerCallback() {
    if(breakRackDirty.exchange(false)) updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));
    if(stepLaneEnabled->load()<=.5f || busy.load() || laneRefreshPending.load()) return;
    const auto playing=runningLane();
    const auto host=tempo();
    const bool hostTempoChanged=playing && playing->sync && host>0. &&
        std::abs(std::clamp(host,30.,320.)-playing->take.laneBpm)>=hostTempoThreshold;
    if(playing && (hostTempoChanged || playing->laneRevision!=laneEditRevision.load(std::memory_order_relaxed)))
        queueLanePlayback(0,LaneRender::refresh);
}
bool Processor::toggleTakePreview(int id) {
    File file;
    {
        const ScopedLock lock(meta);
        const auto capture=std::find_if(captures.begin(),captures.end(),[id](const Capture& c){return c.id==id;});
        if(capture==captures.end() || id<1 || id>std::numeric_limits<int>::max()-firstTakePreviewSlot) return false;
        file=capture->exportFile(get("exportstart")>.5);
        if(file==File{}) return false;
        error.clear();
    }
    const auto generation=beginSamplePreview(firstTakePreviewSlot+id-1);
    if(!generation) return true;
    pool.addJob([this,id,file,generation=*generation] {
        if(generation!=samplePreviewGeneration.load()) return;
        WavAudioFormat wav;
        auto stream=file.createInputStream();
        std::unique_ptr<AudioFormatReader> reader(stream?wav.createReaderFor(stream.release(),true):nullptr);
        if(reader && reader->numChannels==2 && std::isfinite(reader->sampleRate) && reader->sampleRate>0 &&
           reader->lengthInSamples>0 && reader->lengthInSamples<=std::numeric_limits<int>::max()) {
            const int length=int(reader->lengthInSamples);
            auto sample=std::make_shared<Sample>();
            sample->rate=reader->sampleRate;
            sample->left.resize(size_t(length));
            sample->right.resize(size_t(length));
            float* channels[]{sample->left.data(),sample->right.data()};
            if(reader->read(channels,2,0,length)) {
                publishSamplePreview(generation,std::move(sample));
                return;
            }
        }
        auto message="Could not preview Take "+String(id).paddedLeft('0',2)+".";
        const ScopedLock metadataLock(meta);
        const SpinLock::ScopedLockType audioLock(audioGate);
        if(generation==samplePreviewGeneration.load()) {
            previewSample.store(-1);
            error=std::move(message);
        }
    });
    return true;
}
int Processor::previewingTake() const {
    const auto slot=previewSample.load();
    return slot>=firstTakePreviewSlot?slot-firstTakePreviewSlot+1:0;
}
int Processor::takePreviewPosition() {
    const SpinLock::ScopedLockType lock(audioGate);
    return previewingTake() && samplePreview?int(samplePreviewCursor):-1;
}
void Processor::toggleMaterialPreview(int material) {
    if(material>=0 && material<types) prepareRackPreview(material,PreviewRequest::toggle);
}
void Processor::toggleDrumPreview(int row) {
    if(row>=0 && row<drumRows) prepareRackPreview(types+row,PreviewRequest::toggle);
}
int Processor::previewingMaterial() const {
    const auto slot=previewSample.load();
    return slot<types?slot:-1;
}
int Processor::previewingDrum() const {
    const auto slot=previewSample.load();
    return slot>=types && slot<breakPreviewSlot?slot-types:-1;
}
bool Processor::previewingBreak() const {return previewSample.load()==breakPreviewSlot;}
std::optional<uint64_t> Processor::beginSamplePreview(int slot,PreviewRequest request) {
    uint64_t generation;
    Ref previous;
    {
        const SpinLock::ScopedLockType lock(audioGate);
        const bool sameSlot=previewSample.load()==slot;
        if(request==PreviewRequest::restartIfPlaying && !sameSlot) return std::nullopt;
        const bool stopping=sameSlot && request==PreviewRequest::toggle;
        generation=samplePreviewGeneration.fetch_add(1)+1;
        previewSample.store(stopping?-1:slot);
        previous.swap(samplePreview);
        samplePreviewCursor=0.;
        breakPreviewState.reset();
        if(stopping) return std::nullopt;
    }
    return generation;
}
void Processor::publishSamplePreview(uint64_t generation,Ref sample,std::optional<BreakPreviewState> liveBreak) {
    const SpinLock::ScopedLockType lock(audioGate);
    if(generation!=samplePreviewGeneration.load()) return;
    if(!sample || sample->left.empty()) {
        previewSample.store(-1);
        return;
    }
    breakPreviewState=std::move(liveBreak);
    samplePreview=std::move(sample);
}
void Processor::prepareRackPreview(int slot,PreviewRequest request) {
    const auto generation=beginSamplePreview(slot,request);
    if(!generation) return;
    const int palette=int(get("palette"));
    const int tone=get("steplane")>.5?int(get("lanetone")):0;
    const auto blend=get("palblend");
    const int kit=int(get("drumkit"));
    const auto rate=std::clamp(hostRate.load(),8000.,192000.);
    pool.addJob([this,slot,generation=*generation,palette,tone,blend,kit,rate] {
        if(generation!=samplePreviewGeneration.load()) return;
        Ref sample;
        int variant=-1;
        {
            const ScopedLock lock(meta);
            if(slot<types) {
                const auto& row=imported.materials[size_t(slot)];
                variant=row.selected;
                if(variant>=0) sample=row.samples[size_t(variant)].audio;
            } else sample=imported.drums[size_t(slot-types)].audio;
        }
        if(!sample && slot>=types) {
            auto voice=renderDrumVoice(kit,slot-types,rate);
            sample=std::make_shared<Sample>(Sample{rate,std::move(voice.left),std::move(voice.right)});
        } else if(slot<types) {
            const auto choice=rackSampleChoice(variant,sample);
            if(choice.source==RackSampleSource::factory) {
                const auto material=size_t(slot);
                const auto voice=size_t(choice.variant>=0?choice.variant:laneVariant(tone,slot));
                sample=factoryVoice(bank,&synthBank,&textureBank,material,voice,palette);
                if(palette==3 && blend>0. && sample) {
                    const auto& layer=(laneUsesSynthLayer(tone,material)?synthBank:textureBank)[material][voice];
                    if(layer) sample=std::make_shared<Sample>(hybridVoice(*sample,*layer,blend));
                }
            }
        }
        if(sample && sample->rate>rate)
            sample=std::make_shared<Sample>(resampleAtRate(*sample,rate));
        publishSamplePreview(generation,std::move(sample));
    });
}
void Processor::toggleBreakPreview() {
    Params p;
    uint64_t epoch;
    {
        const ScopedLock lock(meta);
        p=params();epoch=breakSourceEpoch;
    }
    if(!previewingBreak() && (busy.load() || !p.lane.enabled || !p.lane.hasBreak())) return;
    const auto generation=beginSamplePreview(breakPreviewSlot);
    if(!generation) return;
    if(p.sync) {
        if(const auto playing=runningLane();playing && playing->sync && tempo()<=0.)
            p.bpm=p.glitch.bpm=playing->take.laneBpm;
    }
    const auto rate=std::clamp(hostRate.load(),8000.,192000.);
    pool.addJob([this,p,rate,epoch,generation=*generation]() mutable {
        if(generation!=samplePreviewGeneration.load()) return;
        Ref audio;
        std::shared_ptr<const RackBreak> rack;
        Custom materials;
        {
            const ScopedLock lock(meta);
            if(epoch!=breakSourceEpoch) {publishSamplePreview(generation,{});return;}
            audio=breakTake.audio;rack=breakRack.rack;
            materials=selectedMaterialAudio(p);
        }
        if(!audio && !rack) {
            p.seed=uint32_t(Random::getSystemRandom().nextInt());
            rack=generateRackBreak(p,materials,rate,allLaneMaterials,epoch);
        }
        const bool fromTake=bool(audio);
        const auto impactStart=rack?rack->impactStart():size_t(0);
        if(!audio && rack) audio=rack->audio;
        const ScopedLock lock(meta);
        if(epoch!=breakSourceEpoch) audio.reset();
        publishSamplePreview(generation,std::move(audio),BreakPreviewState{p.lane,fromTake,impactStart});
    });
}
String Processor::materialLabel(int m) const {
    const ScopedLock lock(meta);
    const auto& row=imported.materials[size_t(m)];
    if(row.selected>=0) {
        const auto& sample=row.samples[size_t(row.selected)];
        if(sample.audio) return sample.name;
        if(row.selected>=factorySampleCount) return "Empty slot";
        return "Factory "+String(row.selected+1).paddedLeft('0',2);
    }
    switch(int(get("palette"))) {
        case 1:return synthNames[size_t(m)];
        case 2:return textureNames[size_t(m)];
        case 3:return "Material + electronic layer";
        default:return "6 factory material hits";
    }
}
String Processor::drumSampleLabel(int row) const {
    const ScopedLock lock(meta);
    const auto& sample=imported.drums[size_t(row)];
    return sample.audio?sample.name:"Factory kit";
}
std::pair<int,String> Processor::breakTakeSelection() const {
    const ScopedLock lock(meta);
    return {breakTakeId,breakTake.name};
}
Ref Processor::breakTakeAudio() const {
    const ScopedLock lock(meta);
    return breakTake.audio;
}
BreakWave Processor::breakTakeWaveform() const {
    const ScopedLock lock(meta);
    return breakTakeWave;
}
BreakWave Processor::breakRackWave(bool fromImpact) const {
    const ScopedLock lock(meta);
    if(!breakRack.rack) return {};
    return fromImpact?breakRack.rack->impactWave:breakRack.rack->fullWave;
}
bool Processor::setBreakTake(int captureId) {
    PreparedBreakTake prepared;
    File file;
    uint64_t epoch;
    {
        const ScopedLock lock(meta);
        if(captureId>0) {
            const auto capture=std::find_if(captures.begin(),captures.end(),[captureId](const Capture& item){return item.id==captureId;});
            if(capture==captures.end()) return false;
            file=capture->exportFile(true);
        }
        invalidateBreakImport();
        epoch=breakSourceEpoch;
    }
    if(captureId>0) prepared=readCapturedBreakTake(file,captureId);
    SampleAssignment retired;
    {
        const ScopedLock lock(meta);
        if(epoch!=breakSourceEpoch || breakImport) return false;
        if(prepared.error.isNotEmpty()) {error=std::move(prepared.error);return false;}
        if(!canEmbedBreakTake(prepared.sample,imported)) {error=breakTakeStorageError;return false;}
        retired=installBreakTake(std::move(prepared.sample),prepared.wave,captureId);
    }
    updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));
    return true;
}
void Processor::invalidateBreakImport() {
    if(breakImport) breakImport->cancelled.store(true);
    breakImport.reset();
}
SampleAssignment Processor::installBreakTake(SampleAssignment selected,BreakWave wave,int captureId) {
    auto retired=std::move(breakTake);
    breakTake=std::move(selected);breakTakeWave=wave;breakTakeId=captureId;
    breakRack={};++breakSourceEpoch;error.clear();
    laneEditRevision.fetch_add(1,std::memory_order_relaxed);
    return retired;
}
uint64_t Processor::requestBreakTakeImport(int captureId) {
    if(captureId<=0) return 0;
    File file;
    std::shared_ptr<BreakImport> request;
    {
        const ScopedLock lock(meta);
        invalidateBreakImport();
        const auto capture=std::find_if(captures.begin(),captures.end(),[captureId](const Capture& item){return item.id==captureId;});
        if(capture==captures.end()) {error="The selected Break Take is no longer available.";return 0;}
        file=capture->exportFile(true);
        request=std::make_shared<BreakImport>();
        request->ticket=++nextBreakImport;
        request->sourceEpoch=breakSourceEpoch;
        request->captureId=captureId;
        breakImport=request;
    }
    // Separate from rendering: a long WAV must not hold up live lane edits. The worker
    // retains only its own result and never calls back into the processor or editor.
    breakImportPool.addJob([file,request] {
        auto cancelled=[&]{return request->cancelled.load(std::memory_order_relaxed);};
        if(cancelled()) return;
        auto prepared=readCapturedBreakTake(file,request->captureId,cancelled);
        if(cancelled()) return;
        request->sample=std::move(prepared.sample);
        request->wave=prepared.wave;
        request->error=std::move(prepared.error);
        request->ready.store(true,std::memory_order_release);
    });
    return request->ticket;
}
Processor::BreakImportStatus Processor::pollBreakTakeImport(uint64_t ticket) {
    std::shared_ptr<BreakImport> request;
    SampleAssignment retired;
    {
        const ScopedLock lock(meta);
        if(!breakImport || breakImport->ticket!=ticket) return BreakImportStatus::inactive;
        if(breakImport->sourceEpoch!=breakSourceEpoch) {invalidateBreakImport();return BreakImportStatus::inactive;}
        if(!breakImport->ready.load(std::memory_order_acquire)) return BreakImportStatus::loading;
        request=std::move(breakImport);
        if(request->error.isNotEmpty()) {error=std::move(request->error);return BreakImportStatus::failed;}
        if(!canEmbedBreakTake(request->sample,imported)) {error=breakTakeStorageError;return BreakImportStatus::failed;}
        retired=installBreakTake(std::move(request->sample),request->wave,request->captureId);
    }
    updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));
    return BreakImportStatus::applied;
}
void Processor::cancelBreakTakeImport(uint64_t ticket) {
    const ScopedLock lock(meta);
    if(breakImport && breakImport->ticket==ticket) invalidateBreakImport();
}
void Processor::clearGeneratedBreak() {
    bool hadRack;
    {
        const ScopedLock lock(meta);
        invalidateBreakImport();
        hadRack=bool(breakRack.rack);
        breakRack={};++breakSourceEpoch;
        if(hadRack) laneEditRevision.fetch_add(1,std::memory_order_relaxed);
    }
    if(hadRack) updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));
}
StoredRackBreak Processor::renderStoredRackBreak(Params p,const Custom& custom,double rate,unsigned materials) const {
    auto rack=std::make_shared<RackBreak>(renderRackBreak(p,bank,custom,rate,&synthBank,&textureBank,materials));
    auto encoded=rack->audio->left.size()>1?encodeSample(*rack->audio):String{};
    return {std::move(rack),std::move(encoded)};
}
std::shared_ptr<const RackBreak> Processor::generateRackBreak(Params p,const Custom& custom,double rate,
                                                             unsigned materials,uint64_t sourceEpoch) {
    auto generated=renderStoredRackBreak(p,custom,rate,materials);
    auto rack=generated.rack;
    if(generated.encoded.isNotEmpty()) {
        const ScopedLock lock(meta);
        if(sourceEpoch==breakSourceEpoch) {
            breakRack=std::move(generated);
            breakRackDirty.store(true);
        }
    }
    return rack;
}
bool Processor::regenerateBreakRack() {
    Params p;
    Custom custom;
    uint64_t epoch;
    {
        const ScopedLock lock(meta);
        p=params();
        if(!p.lane.enabled || !p.lane.hasBreak() || breakTake.audio || busy.exchange(true)) return false;
        invalidateBreakImport();
        epoch=++breakSourceEpoch;
        p.seed=uint32_t(Random::getSystemRandom().nextInt());
        if(breakRack.rack && p.seed==breakRack.rack->recipe.seed) ++p.seed;
        custom=selectedMaterialAudio(p);
    }
    const auto rate=std::clamp(hostRate.load(),8000.,192000.);
    pool.addJob([this,p,custom,rate,epoch] {
        auto generated=renderStoredRackBreak(p,custom,rate,allLaneMaterials);
        {
            const ScopedLock lock(meta);
            if(epoch==breakSourceEpoch) {
                if(generated.encoded.isNotEmpty()) {
                    breakRack=std::move(generated);
                    laneEditRevision.fetch_add(1,std::memory_order_relaxed);
                    breakRackDirty.store(true);
                    error.clear();
                } else {
                    error="Could not regenerate the random rack.";
                }
            }
        }
        busy.store(false);
    });
    return true;
}
Custom Processor::selectedMaterialAudio(Params& p) const {
    Custom custom;
    for(size_t i=0;i<custom.size();++i) {
        const auto& row=imported.materials[i];
        if(row.selected>=0) custom[i]=row.samples[size_t(row.selected)].audio;
        p.materialSlots[i]=row.selected;
    }
    return custom;
}
Processor::RenderSources Processor::snapshotRenderSources(Params& p) const {
    RenderSources sources;
    sources.materials=selectedMaterialAudio(p);
    for(size_t i=0;i<sources.drums.size();++i) sources.drums[i]=imported.drums[i].audio;
    sources.breakAudio=breakTake.audio;
    sources.rack=breakRack.rack;
    return sources;
}
Take Processor::renderTake(Params p,double rate,const Scene* locked,uint64_t sourceEpoch) {
    RenderSources sources;
    {
        const ScopedLock lock(meta);
        sources=snapshotRenderSources(p);
    }
    return renderWithSources(p,rate,std::move(sources),locked,sourceEpoch);
}
Take Processor::renderWithSources(Params p,double rate,RenderSources sources,const Scene* locked,uint64_t sourceEpoch) {
    const auto audible=laneAudibility(p.lane);
    if(p.lane.enabled && audible.breakClip && !sources.breakAudio && !sources.rack) {
        // A queued job may have printed this same source since the save was clicked.
        {
            const ScopedLock lock(meta);
            if(sourceEpoch==breakSourceEpoch) sources.rack=breakRack.rack;
        }
        if(!sources.rack) sources.rack=generateRackBreak(p,sources.materials,rate,allLaneMaterials,sourceEpoch);
    }
    return render(p,bank,sources.materials,rate,locked,&synthBank,&textureBank,sources.drums,
                  sources.breakAudio.get(),sources.rack.get());
}
void Processor::set(StringRef id,float v) {
    if(auto* param=state.getParameter(id)) {
        param->beginChangeGesture();
        param->setValueNotifyingHost(param->convertTo0to1(v));
        param->endChangeGesture();
    }
}
void Processor::restoreParameterDefault(StringRef id) {
    auto* param=state.getParameter(id);
    if(param->getValue()!=param->getDefaultValue())
        set(id,param->convertFrom0to1(param->getDefaultValue()));
}
void Processor::clearGlobalFx() {
    for(const auto* id:kGlitchIds) restoreParameterDefault(modeParameterId(id));
    restoreParameterDefault(modeParameterId("revstyle"));
}
bool Processor::usesIndependentFreeTableSettings() const {
    return stepLaneEnabled->load()<=.5f && get(independentFreeTable)>.5;
}
String Processor::modeParameterId(const char* id) const {
    return usesIndependentFreeTableSettings() && isSharedTableParameter(id)?freeTableParameterId(id):String(id);
}
bool Processor::resetFreeTable() {
    if(stepLaneEnabled->load()>.5f || busy.load()) return false;
    {
        const SpinLock::ScopedLockType lock(audioGate);
        if(next && next->id>0 && !next->loopSamples)
            playGeneration.fetch_add(1);
    }
    {
        const ScopedLock lock(meta);
        if(lastClip && !lastClip->take.lane.enabled) lastClip.reset();
    }
    const auto restore=[this](StringRef id){restoreParameterDefault(id);};
    forEachSharedTableParameter([&](const char* id){restore(freeTableParameterId(id));});
    restore(kFreeFxBypass);
    for(const auto* id:{"angle","power","breaktable"}) restore(id);
    for(const auto* id:kFillIds) if(!isSharedTableParameter(id)) restore(id);
    for(const auto* id:kPlayIds) if(!isSharedTableParameter(id)) restore(id);
    for(const auto& target:kTargetIds) for(const auto* id:target) restore(id);
    set(independentFreeTable,1.f);
    return true;
}
Params Processor::params() const {
    Params p;
    p.lane.enabled=stepLaneEnabled->load()>.5f;
    const bool independent=usesIndependentFreeTableSettings();
    const auto shared=[&](const char* id){return independent?get(freeTableParameterId(id)):get(id);};
    p.angle=get("angle");p.power=get("power");p.speed=shared("speed");p.elasticity=shared("elastic");
    p.pitch=shared("pitch");p.volume=shared("volume");p.dark=shared("dark");p.sync=shared("sync")>.5;
    const auto host=tempo();
    p.shuffle=shared("shuffle")>.5; p.bpm=host>0?host:shared("bpm");
    auto& fx=p.glitch;
    fx.bypassed=get(p.lane.enabled?kLaneFxBypass:kFreeFxBypass)>.5;
    fx.stutter=shared("stutter")>.5;fx.reverse=shared("reverse")>.5;fx.crush=shared("crush")>.5;fx.ring=shared("ring")>.5;
    fx.mix=shared("fxmix");fx.chance=shared("chance");fx.repeats=int(shared("repeats"));fx.step=int(shared("fxstep"));
    fx.reverseLead=shared("revstyle")>.5;fx.crushAmount=shared("crushamt");fx.ringHz=shared("ringhz");fx.bpm=p.sync?p.bpm:shared("bpm");
    p.rack.enabled=get("breaktable")>.5;p.rack.balls=int(shared("balls"));p.rack.mode=int(shared("couple"));
    p.rack.railPockets=p.rack.enabled&&!p.lane.enabled;
    p.rack.pocketSound=p.rack.railPockets&&get(kPocketSound)>.5;
    for(int i=0;i<rackBallLimit;++i) p.rack.ballMaterials[size_t(i)]=int(shared(kRackBallMaterialIds[i]));
    p.rack.depth=shared("coupleamt");p.rack.friction=shared("friction");
    for(size_t i=0;i<p.targets.size();++i) {
        const auto& ids=kTargetIds[i];
        p.targets[i].p={get(ids[0]),get(ids[1])};
        p.targets[i].passThrough=get(ids[2])>.5;
        p.targets[i].r=pads[i].r*(get(ids[3])/100.);
    }
    p.fill.enabled=get("fill")>.5;p.fill.accent=get("accent")>.5;p.fill.glass=get("glass")>.5;
    p.fill.prism=shared("prism")>.5;p.fill.pocket=shared("pocket")>.5;
    p.fill.division=int(get("fillbeats"));p.fill.density=int(get("density"));
    p.play.call=get("callpocket")>.5;p.play.target=int(get("target"));
    p.play.groove=int(get("groove"));p.play.strength=get("groovemix");
    p.play.key=shared("keymode")>.5;p.play.root=int(shared("keyroot"));p.play.scale=int(shared("keyscale"));
    for(int i=0;i<3;++i) p.play.pockets[size_t(i)]={get(kBagAxes[i][0]),get(kBagAxes[i][1])};
    p.palette=int(get("palette"));p.paletteMix=get("palblend");
    readLaneGrid(p.lane);
    p.lane.tone=int(get("lanetone"));
    p.lane.breakPlayback={int(get(kBreakIn)),int(get(kBreakOut)),
                          std::round(get(kBreakSpeed)*100.)*.01,get(kBreakReverse)>.5};
    p.lane.breakMuted=get(kBreakMute)>.5;
    p.lane.breakGainDb=std::round(get(kBreakGain)*10.)*.1;p.lane.breakPan=int(get(kBreakPan));
    p.lane.drumsEnabled=get("drumsenabled")>.5;p.lane.laneMute=get("lanemute")>.5;
    p.lane.drumKit=int(get("drumkit"));p.lane.drumLevel=get("drumlevel");
    if(p.lane.enabled) {
        p.lane.drumMute=get(kDrumGroupMixIds[0])>.5;
        auto readMix=[&](LaneMix& mix,const auto& group,const auto& tracks) {
            mix.solo=get(group[1])>.5;
            for(size_t i=0;i<std::size(tracks);++i) {
                if(get(tracks[i][0])>.5) mix.muted|=1u<<i;
                if(get(tracks[i][1])>.5) mix.soloed|=1u<<i;
            }
        };
        readMix(p.lane.materialMix,kLaneGroupMixIds,kLaneMaterialMixIds);
        readMix(p.lane.drumMix,kDrumGroupMixIds,kDrumRowMixIds);
        for(int i=0;i<4;++i) p.lane.drumMasks[size_t(i)]=uint16_t(get(kDrumIds[i]));
    }
    if(p.lane.enabled)
        for(int i=0;i<16;++i) {
            p.lane.steps[size_t(i)]=int(get(kLaneStepIds[i]));
            p.lane.semitones[size_t(i)]=int(get(kLanePitchIds[i]));
            p.lane.gainDb[size_t(i)]=get(kLaneGainIds[i]);
            p.lane.pan[size_t(i)]=int(get(kLanePanIds[i]));
            p.lane.paletteOverrides[size_t(i)]=int(get(kLanePaletteIds[i]))-1;
            p.lane.rhythms[size_t(i)]=LaneRhythm(int(get(kLaneRhythmIds[i])));
            p.lane.fxMask[size_t(i)]=int(get(kLaneFxIds[i]));
            p.lane.fxMix[size_t(i)]=int(get(kLaneMixIds[i]));
            p.lane.fxReverse[size_t(i)]=int(get(kLaneReverseIds[i]));
        }
    return p;
}
int Processor::laneStepCount() const {
    const auto& grid=laneGridParameters;
    const int count=int(grid.extraCount->load(std::memory_order_relaxed));
    return count>0?count:grid.count->load(std::memory_order_relaxed)>.5f?16:8;
}
void Processor::readLaneGrid(LaneSettings& lane) const {
    const auto& grid=laneGridParameters;
    const int extra=int(grid.extraDivision->load(std::memory_order_relaxed));
    lane.length=laneStepCount();
    lane.division=extra>0?extra+legacyLaneDivisionCount-1:int(grid.division->load(std::memory_order_relaxed));
    lane.swing=grid.swing->load(std::memory_order_relaxed);
    lane.handoff=int(grid.start->load(std::memory_order_relaxed));
    lane.breakEnd=int(grid.end->load(std::memory_order_relaxed));
}
void Processor::setLaneStepCount(int count) {
    count=std::clamp(count,1,maxLaneSteps);
    if(count==8 || count==16) {
        set("lanecount",count==16?1.f:0.f);
        set(extraLaneSteps,0.f);
    } else set(extraLaneSteps,float(count));
}
void Processor::setLaneDivision(int division) {
    division=std::clamp(division,0,int(laneDivisions.size())-1);
    if(division<legacyLaneDivisionCount) {
        set("lanediv",float(division));
        set(extraLaneDivision,0.f);
    } else set(extraLaneDivision,float(division-legacyLaneDivisionCount+1));
}
bool Processor::loadFactoryLane(int index) {
    if(index<0 || index>=int(std::size(factoryLaneNames))) return false;
    return applyBuiltInLane(factoryLane(size_t(index)),{factoryLaneNames[index],index});
}
bool Processor::loadInitLane() {
    FactoryLane patch;
    patch.lane.steps.fill(0);
    return applyBuiltInLane(patch,{initPresetName,-1});
}
bool Processor::applyBuiltInLane(const FactoryLane& patch,LanePresetSelection selection) {
    if(busy.load()) return false;
    const auto& lane=patch.lane;const auto& fx=patch.fx;
    setLaneStepCount(lane.count());setLaneDivision(lane.division);
    set("laneswing",float(lane.swing));set("lanehandoff",float(lane.handoff));
    set(breakEndId,float(lane.breakEnd));
    set(kBreakIn,float(lane.breakPlayback.in));set(kBreakOut,float(lane.breakPlayback.out));
    set(kBreakSpeed,float(lane.breakPlayback.speed));set(kBreakReverse,float(lane.breakPlayback.reverse));
    set(kBreakMute,lane.breakMuted?1.f:0.f);
    set(kBreakGain,float(lane.breakGainDb));set(kBreakPan,float(lane.breakPan));
    set("drumsenabled",patch.drums);set("lanemute",patch.laneMute);
    forEachLaneMixerId([&](const char* id){set(id,0.f);});
    set("drumkit",float(patch.kit));set("drumlevel",.82f);
    for(int i=0;i<4;++i) set(kDrumIds[i],float(patch.drumMasks[size_t(i)]));
    set("lanelocks",0);set("lanetone",0);set("laneroll",0);
    set("palette",float(patch.palette));set("palblend",float(defaultHybridMix));
    set("stutter",fx.stutter);set("reverse",fx.reverse);set("crush",fx.crush);set("ring",fx.ring);
    set("fxmix",float(fx.mix));set("chance",float(fx.chance));
    set("fxstep",float(fx.step));set("repeats",float(fx.repeats));
    set("crushamt",float(fx.crushAmount));set("ringhz",float(fx.ringHz));set("revstyle",fx.reverseLead);
    set(kLaneFxBypass,0.f);
    for(int i=0;i<16;++i) {
        set(kLaneStepIds[i],float(lane.steps[size_t(i)]));set(kLanePitchIds[i],float(lane.semitones[size_t(i)]));
        set(kLaneGainIds[i],float(lane.gainDb[size_t(i)]));set(kLaneFxIds[i],float(lane.fxMask[size_t(i)]));
        set(kLanePanIds[i],float(lane.pan[size_t(i)]));
        set(kLanePaletteIds[i],float(lane.paletteOverrides[size_t(i)]+1));
        set(kLaneRhythmIds[i],float(lane.rhythms[size_t(i)]));
        set(kLaneMixIds[i],float(lane.fxMix[size_t(i)]));set(kLaneReverseIds[i],float(lane.fxReverse[size_t(i)]));
    }
    bool metadataChanged;
    {
        const ScopedLock lock(meta);
        laneUndo.reset();
        const bool hadTake=breakTake.audio||breakRack.rack;
        metadataChanged=hadTake || lanePreset.name!=selection.name || lanePreset.factoryIndex!=selection.factoryIndex;
        lanePreset=std::move(selection);
        invalidateBreakImport();
        breakTake={};breakTakeWave={};breakTakeId=0;breakRack={};++breakSourceEpoch;
        if(hadTake) laneEditRevision.fetch_add(1,std::memory_order_relaxed);
    }
    if(metadataChanged) updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));
    queueLanePlayback(0,LaneRender::replace);
    return true;
}
String Processor::serialiseLanePreset() const {
    XmlElement e("FUN_BILLIARDS_LANE");
    e.setAttribute("schema",3);
    auto write=[&](const char* id){e.setAttribute(id,get(id));};
    forEachLanePresetId(write);forEachLanePresetDrumId(write);forEachLaneMixerId(write);
    for(auto* id:extraLaneGridIds) write(id);
    write(breakEndId);
    write(kLaneFxBypass);
    for(auto* id:kBreakSettingIds) write(id);
    for(auto* id:kLanePanIds) write(id);
    for(auto* id:kLanePaletteIds) write(id);
    for(auto* id:kLaneRhythmIds) write(id);
    SampleAssignments samples;
    SampleAssignment take;
    StoredRackBreak rack;
    {ScopedLock lock(meta);samples=imported;take=breakTake;rack=breakRack;}
    appendSamples(e,samples);
    appendBreakTake(e,take);
    appendRackBreak(e,rack);
    return e.toString();
}
bool Processor::saveLanePreset(const File& target) {
    if(target==File{}) return false;
    const auto text=serialiseLanePreset();
    const auto bytes=text.getNumBytesAsUTF8();
    if(bytes==0 || bytes>maxPresetBytes) return false;
    TemporaryFile temp(target,TemporaryFile::useHiddenFile);
    {
        auto stream=temp.getFile().createOutputStream();
        if(!stream || !stream->write(text.toRawUTF8(),bytes)) return false;
        stream->flush();
        if(stream->getStatus().failed()) return false;
    }
    if(!temp.overwriteTargetFileWithTemporary()) return false;
    {const ScopedLock lock(meta);lanePreset={target.getFileNameWithoutExtension(),-1};}
    updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));
    return true;
}
bool Processor::loadLanePreset(const String& xml,const String& name) {
    if(xml.getNumBytesAsUTF8()>maxPresetBytes || busy.load()) return false;
    const auto tree=parseXML(xml);
    if(!tree || !tree->hasTagName("FUN_BILLIARDS_LANE")) return false;
    const int schema=tree->getIntAttribute("schema");
    if(schema<1 || schema>3 || (schema<3 && xml.length()>65536)) return false;
    std::optional<SampleAssignments> samples;
    if(schema==3) {
        const auto* assets=tree->getChildByName(sampleAssetsTag);
        if(!assets || !(samples=readSamples(*assets))) return false;
    }
    BreakWave takeWave;
    auto take=readBreakTake(*tree,takeWave);
    auto rack=readRackBreak(*tree);
    if(!take || !rack || (take->audio && rack->rack)) return false;
    std::vector<std::pair<const char*,float>> edits;
    bool valid=true;
    auto parse=[&](const char* id){
        const auto sv=tree->getStringAttribute(id);
        std::istringstream stream(sv.toStdString());
        stream.imbue(std::locale::classic());float value=0.;
        const bool number=(stream>>value) && stream.peek()==std::char_traits<char>::eof();
        auto* param=state.getParameter(id);
        if(!number || !std::isfinite(value) || !param ||
           value<param->getNormalisableRange().start-1.e-5f || value>param->getNormalisableRange().end+1.e-5f) valid=false;
        else edits.emplace_back(id,value);
    };
    forEachLanePresetId(parse);
    auto useDefault=[&](const char* id) {
        auto* param=state.getParameter(id);
        edits.emplace_back(id,param->convertFrom0to1(param->getDefaultValue()));
    };
    if(tree->hasAttribute(breakEndId)) parse(breakEndId);
    else useDefault(breakEndId);
    if(tree->hasAttribute(kLaneFxBypass)) parse(kLaneFxBypass);
    else useDefault(kLaneFxBypass);
    for(auto* id:extraLaneGridIds) {
        if(tree->hasAttribute(id)) parse(id);
        else useDefault(id);
    }
    for(auto* id:kBreakSettingIds) {
        if(tree->hasAttribute(id)) parse(id);
        else useDefault(id);
    }
    if(schema>=2) forEachLanePresetDrumId(parse);
    else forEachLanePresetDrumId(useDefault);
    forEachLaneMixerId([&](const char* id) {
        if(schema>=2 && tree->hasAttribute(id)) parse(id);
        else useDefault(id);
    });
    for(auto* id:kLanePanIds) {
        if(tree->hasAttribute(id)) parse(id);
        else useDefault(id);
    }
    for(auto* id:kLanePaletteIds) {
        if(tree->hasAttribute(id)) parse(id);
        else useDefault(id);
    }
    for(auto* id:kLaneRhythmIds) {
        if(tree->hasAttribute(id)) parse(id);
        else useDefault(id);
    }
    if(!valid) return false;
    for(const auto& edit:edits) set(edit.first,edit.second);
    bool metadataChanged;
    {
        const ScopedLock lock(meta);
        laneUndo.reset();
        const bool sourceChanged=bool(samples)||breakTake.audio||take->audio||breakRack.rack||rack->rack;
        metadataChanged=sourceChanged || lanePreset.name!=name || lanePreset.factoryIndex>=0;
        lanePreset={name,-1};
        if(samples) imported=std::move(*samples);
        invalidateBreakImport();
        breakTake=std::move(*take);breakTakeWave=takeWave;breakTakeId=0;
        breakRack=std::move(*rack);++breakSourceEpoch;
        if(sourceChanged) laneEditRevision.fetch_add(1,std::memory_order_relaxed);
    }
    if(metadataChanged) updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));
    queueLanePlayback(0,LaneRender::replace);
    return true;
}
void Processor::setLaneGain(int slot,float db) {
    if(slot<0 || slot>=16) return;
    const int voice=int(get(kLaneStepIds[slot]));
    if(voice<=0) return;
    if(voice>types) set(kLaneStepIds[slot],float(voice-types)); // convert a legacy accent to explicit gain
    const auto* id=kLaneGainIds[slot];
    const auto gain=state.getParameter(id)->getNormalisableRange().snapToLegalValue(db);
    if(std::abs(gain-get(id))>1.e-4) set(id,gain);
}
void Processor::clearLaneSlot(int slot) {
    if(slot<0 || slot>=16) return;
    set(kLaneStepIds[slot],0);set(kLanePitchIds[slot],0);set(kLaneGainIds[slot],0);
    set(kLanePanIds[slot],0);
    set(kLanePaletteIds[slot],0);
    set(kLaneRhythmIds[slot],0);
}
void Processor::moveTarget(size_t index,V position) {
    if(index>=pads.size()) return;
    const auto targets=params().targets;
    const auto& target=targets[index];
    const auto edge=target.r+radius;
    position.x=std::clamp(position.x,edge,width-edge);
    position.y=std::clamp(position.y,edge,height-edge);
    if((position-start).len()<edge+.002) return;
    for(size_t i=0;i<targets.size();++i)
        if(i!=index && (position-targets[i].p).len()<target.r+targets[i].r+.002) return;
    const auto& ids=kTargetIds[index];
    if(std::abs(position.x-target.p.x)>=.0005) set(ids[0],float(position.x));
    if(std::abs(position.y-target.p.y)>=.0005) set(ids[1],float(position.y));
}
void Processor::resizeTarget(size_t index,int percent) {
    if(index>=pads.size()) return;
    const auto targets=params().targets;
    const auto centre=targets[index].p;
    double clearance=std::min({centre.x,width-centre.x,centre.y,height-centre.y,
                               (centre-start).len()-.002})-radius;
    for(size_t i=0;i<targets.size();++i)
        if(i!=index) clearance=std::min(clearance,(centre-targets[i].p).len()-targets[i].r-.002);
    const auto limit=int(std::floor(100.*clearance/pads[index].r+1.e-4));
    const auto* id=kTargetIds[index][3];
    const auto current=int(get(id));
    // Allow a target to shrink if host automation has already moved it into a tight space.
    const auto maximum=std::min(kTargetMaxSize,std::max(limit,current));
    const auto size=std::clamp(percent,kTargetMinSize,maximum);
    if(size!=current) set(id,float(size));
}
void Processor::toggleLaneLock(int i) {
    if(i>=0 && i<16) set("lanelocks",float(laneLocks()^(uint16_t(1)<<i)));
}
void Processor::applyLaneRoll(const LaneSettings& from,const LaneSettings& to,int count) {
    for(int i=0;i<count;++i) {
        if(from.steps[size_t(i)]!=to.steps[size_t(i)]) set(kLaneStepIds[i],float(to.steps[size_t(i)]));
        if(from.semitones[size_t(i)]!=to.semitones[size_t(i)]) set(kLanePitchIds[i],float(to.semitones[size_t(i)]));
        if(from.gainDb[size_t(i)]!=to.gainDb[size_t(i)]) set(kLaneGainIds[i],float(to.gainDb[size_t(i)]));
        if(from.pan[size_t(i)]!=to.pan[size_t(i)]) set(kLanePanIds[i],float(to.pan[size_t(i)]));
        if(from.paletteOverrides[size_t(i)]!=to.paletteOverrides[size_t(i)])
            set(kLanePaletteIds[i],float(to.paletteOverrides[size_t(i)]+1));
        if(from.rhythms[size_t(i)]!=to.rhythms[size_t(i)])
            set(kLaneRhythmIds[i],float(to.rhythms[size_t(i)]));
    }
    if(from.tone!=to.tone) set("lanetone",float(to.tone));
}
bool Processor::rollPattern(uint32_t seed,int face) {
    auto p=params();
    if(!p.lane.enabled || busy.load()) return false;
    const auto locks=laneLocks();
    const int mode=int(get("laneroll"));
    const auto rolled=locks==0 && mode==0?rollLane(p.lane,seed,face):selectiveRollLane(p.lane,seed,face,locks,mode);
    if(rolled.steps==p.lane.steps && rolled.semitones==p.lane.semitones &&
       rolled.gainDb==p.lane.gainDb && rolled.pan==p.lane.pan &&
       rolled.paletteOverrides==p.lane.paletteOverrides && rolled.rhythms==p.lane.rhythms &&
       rolled.tone==p.lane.tone) return false;
    {ScopedLock l(meta);laneUndo=p.lane;}
    applyLaneRoll(p.lane,rolled,rolled.count());
    queueLanePlayback(seed,LaneRender::replace);
    return true;
}
bool Processor::rotateLanePattern(int direction) {
    const auto lane=params().lane;
    if(!lane.enabled || busy.load() || (direction!=-1 && direction!=1)) return false;
    const auto shifted=rotateLane(lane,direction);
    const int count=lane.count();
    {
        const ScopedLock lock(meta);
        if(laneUndo && laneUndo->count()==count) *laneUndo=rotateLane(*laneUndo,direction);
    }
    applyLaneRoll(lane,shifted,count);
    for(int i=0;i<count;++i) {
        const auto slot=size_t(i);
        if(lane.fxMask[slot]!=shifted.fxMask[slot]) set(kLaneFxIds[i],float(shifted.fxMask[slot]));
        if(lane.fxMix[slot]!=shifted.fxMix[slot]) set(kLaneMixIds[i],float(shifted.fxMix[slot]));
        if(lane.fxReverse[slot]!=shifted.fxReverse[slot]) set(kLaneReverseIds[i],float(shifted.fxReverse[slot]));
    }
    const auto locks=laneLocks(), shiftedLocks=rotateLaneMask(locks,count,direction);
    if(shiftedLocks!=locks) set("lanelocks",float(shiftedLocks));
    if(shifted.handoff!=lane.handoff) set("lanehandoff",float(shifted.handoff));
    if(shifted.breakEnd!=lane.breakEnd) set(breakEndId,float(shifted.breakEnd));
    // The live edit refresh keeps the current beat and the random rack's seed.
    return true;
}
bool Processor::undoRoll() {
    auto p=params();
    if(!p.lane.enabled || busy.load()) return false;
    std::optional<LaneSettings> restore;
    {ScopedLock l(meta);restore=laneUndo;laneUndo.reset();}
    if(!restore) return false;
    applyLaneRoll(p.lane,*restore,restore->count());
    queueLanePlayback(0,LaneRender::replace);
    return true;
}
bool Processor::canShootClub() const {
    if(busy.load()) return false;
    ScopedLock l(meta);
    if(club.won) return false;
    if(!clubReplay || !clubReplay->clip) return true;
    const auto& c=*clubReplay->clip;
    if(c.playGeneration!=playGeneration.load()) return true;
    if(audibleClip.load()!=c.id) return false; // published but the audio thread has not started it
    const auto cursor=playedSamples.load();
    return cursor<0 || double(cursor)/c.take.rate>=c.take.scene.stop;
}
bool Processor::resetClub() {
    if(busy.load()) return false;
    stop();ScopedLock l(meta);
    club=newClubRound();clubReplay.reset();return true;
}
bool Processor::shootClub(double angle,double power) {
    if(!canShootClub() || busy.exchange(true)) return false;
    const auto sr=std::clamp(hostRate.load(),8000.,192000.);
    const auto g=playGeneration.load();
    const auto snapshot=currentClub();
    const auto p=clubShotParams(angle,power,515921u+uint32_t(snapshot.shots)*773u);
    pool.addJob([this,sr,g,snapshot,p] {
        auto s=traceBreak(p,&snapshot.balls);
        auto result=settleClubShot(snapshot,s);
        auto c=std::make_shared<Clip>();
        c->take=renderSingle(p,bank,{},sr,&s);
        const auto ends=size_t(std::llround((s.stop+.18)*sr));
        c->take.left.resize(std::max(ends,c->take.left.size()));
        c->take.right.resize(c->take.left.size());
        addClubPotSounds(c->take,result.marks);
        addClubVictory(c->take,result.winTime);
        c->id=-++clubSerial;c->sync=false;c->playGeneration=g;
        auto r=std::make_shared<ClubReplay>();
        r->clip=c;r->before=snapshot;r->after=std::move(result.next);
        r->marks=std::move(result.marks);r->winTime=result.winTime;
        {
            ScopedLock l(meta);
            club=r->after;
            if(club.won) clubBest=std::max(clubBest,club.score);
            clubReplay=r;
            publishPlayback(c);
        }
        busy.store(false);
    });
    return true;
}
bool Processor::powerBreak() {
    if(busy.load() || get("steplane")>.5) return false;
    set("breaktable",1);set("angle",0);set("power",1);setModeParameter("speed",1.55f);
    return fire(false);
}
namespace {
void prepareLaneLoop(Clip& clip) {
    const auto& take=clip.take;
    const auto gridSamples=size_t(std::llround(take.scene.stop*take.rate));
    if(gridSamples==0) return;
    const auto cycles=std::max(size_t(1),(take.left.size()+gridSamples-1)/gridSamples);
    clip.loopSamples=take.breakScene?cycles*gridSamples:gridSamples;
    if(take.breakScene || cycles==1) return;

    // Build up overlapping tails from the first repeat. The last cycle is the steady loop.
    const auto foldTails=[&](const std::vector<float>& source,std::vector<float>& playback) {
        playback=source;
        playback.resize(cycles*gridSamples);
        for(size_t i=gridSamples;i<playback.size();++i)
            playback[i]=mixSaturated(playback[i],playback[i-gridSamples]);
    };
    foldTails(take.left,clip.loopAudio[0]);
    foldTails(take.right,clip.loopAudio[1]);
}
uint32_t laneSeed(const LaneSettings& lane,uint32_t seed) {
    if(!lane.hasBreak()) return 0x51a7e244u;
    return seed?seed:uint32_t(Random::getSystemRandom().nextInt());
}
bool hasProgrammedLane(const LaneSettings& lane) {
    if(lane.playsBreak()) return true;
    if(std::any_of(lane.steps.begin(),lane.steps.begin()+lane.count(),[](int step){return step>0;})) return true;
    const auto visible=(1u<<lane.count())-1u;
    return lane.drumsEnabled && std::any_of(lane.drumMasks.begin(),lane.drumMasks.end(),
        [visible](uint16_t hits){return (hits&visible)!=0;});
}
constexpr auto emptyLaneError="Lane is empty. Enable a drum hit or add a ball.";
constexpr auto silentLaneError="Nothing audible to save. Check the mixer.";
constexpr auto captureError="A temporary WAV could not be written.";
}
bool Processor::queueLanePlayback(uint32_t seed,LaneRender request) {
    if(stepLaneEnabled->load()<=.5f) return false;
    const bool replace=request!=LaneRender::start;
    const bool refresh=request==LaneRender::refresh;
    auto& pending=refresh?laneRefreshPending:busy;
    const auto previous=replace?runningLane():nullptr;
    if((replace && !previous) || (refresh && busy.load()) || pending.exchange(true)) return false;
    const auto generation=previous?previous->playGeneration:playGeneration.load();
    const auto revision=laneEditRevision.load(std::memory_order_relaxed);
    Params p;
    uint64_t sourceEpoch;
    {ScopedLock lock(meta);p=params();sourceEpoch=breakSourceEpoch;}
    if(previous && previous->sync && p.sync && tempo()<=0.) {
        p.bpm=p.glitch.bpm=previous->take.laneBpm;
    }
    p.seed=laneSeed(p.lane,seed);
    const auto sr=std::clamp(hostRate.load(),8000.,192000.);
    pool.addJob([this,p,sr,generation,revision,replace,refresh,sourceEpoch] {
        if(generation==playGeneration.load() && (!refresh || !busy.load())) {
            auto clip=std::make_shared<Clip>();
            clip->take=renderTake(p,sr,nullptr,sourceEpoch);
            clip->id=++serial;clip->sync=p.sync;clip->playGeneration=generation;
            clip->laneRevision=revision;
            prepareLaneLoop(*clip);
            const bool didRender=clip->loopSamples && (!clip->take.left.empty() || replace || hasProgrammedLane(p.lane));
            const ScopedLock lock(meta);
            // An explicit transport or preset action queued behind a refresh takes precedence.
            if(didRender && (!refresh || !busy.load()) && publishPlayback(clip,replace)) {
                lastClip=clip;
                error.clear();
            } else if(!didRender && generation==playGeneration.load()) error=emptyLaneError;
        }
        (refresh?laneRefreshPending:busy).store(false);
    });
    return true;
}
Capture Processor::writeCapture(const Take& take,int sourceClip) {
    const int id=captureSerial+1;
    const auto base="Fun Billiards Take "+String(id).paddedLeft('0',3);
    const auto sourceFrames=take.left.size();
    // A short, bounded Break can be the only audible part of a Lane take. Keep its
    // whole grid for alignment without touching the playback render or cutting natural tails.
    const auto gridFrames=take.lane.enabled?
        size_t(std::llround(take.scene.stop*take.rate)):size_t(0);
    const auto padFrames=std::max(gridFrames,sourceFrames)-sourceFrames;
    const auto write=[&](const File& file,size_t offset,size_t padding) -> File {
        WavAudioFormat wav;
        std::unique_ptr<OutputStream> stream=file.createOutputStream();
        if(!stream) return {};
        std::unique_ptr<AudioFormatWriter> writer(wav.createWriterFor(stream.get(),take.rate,2,24,{},0));
        if(!writer) {stream.reset();file.deleteFile();return {};}
        stream.release();
        const float* channels[]{take.left.data()+offset,take.right.data()+offset};
        bool ok=writer->writeFromFloatArrays(channels,2,int(sourceFrames-offset));
        if(ok && padding) {
            constexpr std::array<float,4096> silence{};
            const float* zeros[]{silence.data(),silence.data()};
            while(ok && padding) {
                const auto block=std::min(padding,silence.size());
                ok=writer->writeFromFloatArrays(zeros,2,int(block));
                padding-=block;
            }
        }
        writer.reset();
        if(!ok || file.getSize()<45) {file.deleteFile();return {};}
        return file;
    };
    const auto offset=captureStart(take,true);
    const auto file=write(session.getChildFile(base+".wav"),0,padFrames);
    if(file==File{}) return {};
    const auto trimmed=offset>0 || padFrames>0?write(session.getChildFile(base+" - Trim.wav"),offset,0):file;
    if(trimmed==File{}) {file.deleteFile();return {};}
    ++captureSerial;
    return {file,id,int(take.audibleHits),double(sourceFrames+padFrames)/take.rate,take.wave,trimmed,
            double(offset)/take.rate,sourceClip,double(padFrames)/take.rate};
}
bool Processor::saveLane() {
    Params p;
    uint64_t sourceEpoch;
    RenderSources sources;
    if(stepLaneEnabled->load()<=.5f || busy.exchange(true)) return false;
    auto source=runningLane();
    {
        const ScopedLock lock(meta);
        const auto revision=laneEditRevision.load(std::memory_order_relaxed);
        p=params();sourceEpoch=breakSourceEpoch;
        if(!p.lane.enabled) {busy.store(false);return false;}
        const auto host=tempo();
        if(p.sync && source && source->sync && host<=0.)
            p.bpm=p.glitch.bpm=source->take.laneBpm;
        const auto bpm=std::clamp(p.sync?p.bpm:p.glitch.bpm,30.,320.);
        if(!source || source->laneRevision!=revision || source->sync!=p.sync ||
           std::abs(source->take.laneBpm-bpm)>=hostTempoThreshold) {
            source.reset();
            p.seed=laneSeed(p.lane,0);
            sources=snapshotRenderSources(p);
        }
    }
    const auto sr=std::clamp(hostRate.load(),8000.,192000.);
    pool.addJob([this,p,sr,source,sourceEpoch,sources=std::move(sources)]() mutable {
        Take rendered;
        if(!source) rendered=renderWithSources(p,sr,std::move(sources),nullptr,sourceEpoch);
        const auto& take=source?source->take:rendered;
        const auto capture=take.left.empty()?Capture{}:writeCapture(take,source?source->id:0);
        {
            const ScopedLock lock(meta);
            error=take.left.empty()?(hasProgrammedLane(take.lane)?silentLaneError:emptyLaneError):
                capture.file==File{}?captureError:String{};
            if(capture.file!=File{}) captures.push_back(capture);
        }
        busy.store(false);
    });
    return true;
}
bool Processor::fire(bool random, uint32_t seed, bool reroll) {
    if(stepLaneEnabled->load()>.5f) return !random && !reroll && queueLanePlayback(seed,LaneRender::start);
    auto p=params();
    const auto locked=reroll?latest():std::shared_ptr<const Clip>{};
    if(reroll && (!locked || locked->take.lane.enabled)) return false;
    if(busy.exchange(true)) return false;
    const auto requestedGeneration=playGeneration.load();
    const auto sr=std::clamp(hostRate.load(),8000.,192000.);
    std::shared_ptr<Scene> rolledScene;
    auto& rng=Random::getSystemRandom();
    p.seed=seed?seed:uint32_t(rng.nextInt());
    if(random) {
        auto draw=[&] {
            p.angle=double(rng.nextInt(360)-180);p.power=.01*double(40+rng.nextInt(61));
        };
        draw();
        if(p.rack.enabled) {
            // Retry weak shots that stop before making contact.
            for(int i=0;i<3;++i) {
                auto scene=traceBreak(p);
                if(!scene.hits.empty() || scene.called>=0 || scene.lastRailPocketTime()>=0.) {
                    rolledScene=std::make_shared<Scene>(std::move(scene));break;
                }
                draw();
            }
            if(!rolledScene) {p.angle=-180;p.power=1.;}
        }
        set("angle",float(p.angle));set("power",float(p.power));
    }
    pool.addJob([this,p,sr,locked,rolledScene,requestedGeneration] {
        auto c=std::make_shared<Clip>();
        c->take=renderTake(p,sr,locked?&locked->take.scene:rolledScene.get());
        c->id=++serial;c->sync=p.sync;c->playGeneration=requestedGeneration;
        const auto lastPocket=c->take.scene.lastRailPocketTime();
        if(lastPocket>=0.)
            c->visualFrames=size_t(std::ceil((pocketPlaybackTime(c->take,lastPocket)+railPocketSinkSeconds+.04)*sr));
        const bool hasAudio=!c->take.left.empty();
        auto capture=hasAudio?writeCapture(c->take,c->id):Capture{};
        c->file=capture.file;
        {
            const ScopedLock lock(meta);
            if(!hasAudio && c->visualFrames==0) {
                error="No impact. Try more force, speed, or a different angle.";
            } else {
                error=hasAudio && capture.file==File{}?captureError:String{};
                publishPlayback(c);
                lastClip=c;
                if(capture.file!=File{}) captures.push_back(std::move(capture));
            }
        }
        busy.store(false);
    });
    return true;
}
void Processor::loadSample(int material,File file) {
    loadMaterialSample(material,-1,file);
}
void Processor::loadMaterialSample(int material,int slot,const File& file) {
    if(material<0 || material>=types || slot< -1 || slot>=materialSlotCount) return;
    auto sample=readSampleFile(file);
    {
        const ScopedLock lock(meta);
        if(!sample) {error="Could not read "+file.getFileName()+".";return;}
        auto& row=imported.materials[size_t(material)];
        if(!sample->audio) row={};
        else {
            if(slot<0) {
                const auto free=std::find_if(row.samples.begin()+factorySampleCount,row.samples.end(),
                                             [](const auto& item){return !item.audio;});
                if(free==row.samples.end()) {error="Sample row full. Choose a slot to replace.";return;}
                slot=int(free-row.samples.begin());
            }
            if(!canEmbedBreakTake(breakTake,imported,&row.samples[size_t(slot)],&*sample)) {
                error=breakTakeStorageError;return;
            }
            row.samples[size_t(slot)]=std::move(*sample);
            row.selected=slot;
        }
        error.clear();
        laneEditRevision.fetch_add(1,std::memory_order_relaxed);
    }
    prepareRackPreview(material,PreviewRequest::restartIfPlaying);
    updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));
}
int Processor::selectedMaterialSlot(int material) const {
    const ScopedLock lock(meta);
    return material>=0 && material<types?imported.materials[size_t(material)].selected:-1;
}
void Processor::selectMaterialSlot(int material,int slot) {
    if(material<0 || material>=types || slot< -1 || slot>=materialSlotCount) return;
    {
        const ScopedLock lock(meta);
        auto& selected=imported.materials[size_t(material)].selected;
        if(selected==slot) return;
        selected=slot;
        laneEditRevision.fetch_add(1,std::memory_order_relaxed);
    }
    prepareRackPreview(material,PreviewRequest::restartIfPlaying);
    updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));
}
void Processor::loadDrumSample(int row,File file) {
    if(row<0 || row>=drumRows) return;
    auto sample=readSampleFile(file);
    {
        const ScopedLock lock(meta);
        if(!sample) {
            error="Could not read "+file.getFileName()+".";
            return;
        }
        if(!canEmbedBreakTake(breakTake,imported,&imported.drums[size_t(row)],&*sample)) {
            error=breakTakeStorageError;return;
        }
        imported.drums[size_t(row)]=std::move(*sample);
        error.clear();
        laneEditRevision.fetch_add(1,std::memory_order_relaxed);
    }
    prepareRackPreview(types+row,PreviewRequest::restartIfPlaying);
    updateHostDisplay(ChangeDetails{}.withNonParameterStateChanged(true));
}
void Processor::prepareToPlay(double sr,int) {
    hostRate.store(sr);
    hostBpm.store(0.);
    releaseResources();
}
void Processor::releaseResources() {
    const SpinLock::ScopedLockType l(audioGate);
    // A worker may still be rendering a shot, lane or audition that has not
    // been published yet. Invalidate those playback requests even if the
    // current preview markers are already clear. The capture job can still
    // finish writing its take; only publication to the transport is stale.
    playGeneration.fetch_add(1);
    samplePreviewGeneration.fetch_add(1);
    previewSample.store(-1);
    active=nullptr;
    playPending=false;
    queued=false;
    fadeRemaining=0;
    laneTempoPhaseDelta=0.;
    laneHostClock={};
    audibleClip.store(0);
    playedSamples.store(-1);
}
bool Processor::isBusesLayoutSupported(const BusesLayout& l) const {
    return l.getMainOutputChannelSet()==AudioChannelSet::stereo() || l.getMainOutputChannelSet()==AudioChannelSet::mono();
}
namespace {
float interpolateFrame(const std::vector<float>& source,size_t frame,size_t nextFrame,float fraction) {
    const float following=nextFrame<source.size()?source[nextFrame]:0.f;
    return source[frame]+(following-source[frame])*fraction;
}
struct StereoFrame { float left=0.f,right=0.f; };
struct PlaybackAudio {
    PlaybackAudio(const Clip& clip,double rate)
        : left(clip.loopAudio[0].empty()?clip.take.left:clip.loopAudio[0]),
          right(clip.loopAudio[1].empty()?clip.take.right:clip.loopAudio[1]),
          loop(clip.loopSamples),frames(std::max({left.size(),loop,clip.visualFrames})),increment(clip.take.rate/rate) {}

    StereoFrame read(double& cursor) const {
        if(loop && cursor>=double(frames))
            cursor=double(frames-loop)+std::fmod(cursor-double(frames),double(loop));
        const auto frame=size_t(cursor);
        const auto fraction=float(cursor-double(frame));
        cursor+=increment;
        if(frame>=left.size()) return {}; // Silence between the end of a Relay and its next grid start.
        const auto following=frame+1<frames?frame+1:loop?frames-loop:frame;
        return {interpolateFrame(left,frame,following,fraction),interpolateFrame(right,frame,following,fraction)};
    }

    double seek(double elapsedFrames) const {
        if(!std::isfinite(elapsedFrames)) return 0.;
        const auto rounded=std::round(elapsedFrames);
        if(std::abs(elapsedFrames-rounded)<1.e-6) elapsedFrames=rounded;
        if(elapsedFrames>=0. && elapsedFrames<double(frames)) return elapsedFrames;
        // Outside the initial build-up, read the matching position in the steady loop.
        const auto phase=std::fmod(elapsedFrames,double(loop));
        return double(frames-loop)+(phase<0.?phase+loop:phase);
    }

    const std::vector<float>& left;
    const std::vector<float>& right;
    const size_t loop,frames;
    const double increment;
};
}
int Processor::mixBreakPreview(AudioBuffer<float>& buffer,double rate,const Sample& source,BreakPreviewState& preview) {
    const auto read=[](const std::atomic<float>* parameter){return parameter->load(std::memory_order_relaxed);};
    const auto& p=breakPreviewParameters;
    readLaneGrid(preview.lane);
    if(!preview.lane.hasBreak()) {
        previewSample.store(-1);
        return 0;
    }
    const BreakPlayback playback{int(read(p.in)),int(read(p.out)),std::round(read(p.speed)*100.)*.01,read(p.reverse)>.5f};
    std::optional<size_t> windowFrames;
    if(preview.lane.breakEnd>0 || preview.fromTake || !playback.isDefault()) {
        double bpm=read(p.manualBpm);
        if(read(p.sync)>.5f) {
            const auto host=tempo();
            if(host>0.) bpm=host;
            else if(active && active->loopSamples && active->sync) bpm=active->take.laneBpm;
        }
        const auto window=breakWindow(preview.lane,bpm,rate);
        windowFrames=window.end-window.start;
    }
    const BreakPreviewValues values{playback,std::round(read(p.gain)*10.)*.1,int(read(p.pan)),windowFrames};
    auto& current=preview.current;
    if(!current.slice.frames || !(values==current.values)) {
        const auto slice=breakSlice(playback,source,rate,windowFrames?preview.impactStart:0,windowFrames);
        const auto previousFrames=current.slice.frames;
        auto cursor=current.cursor;
        if(previousFrames && slice.frames!=previousFrames)
            cursor=size_t(double(cursor)*double(slice.frames)/double(previousFrames));
        if(slice.frames) cursor=std::min(cursor,slice.frames-1);
        // Keep the position in the audition and crossfade its old and new settings.
        preview.previous=current;
        preview.fadeLength=preview.fadeRemaining=previousFrames?
            std::min(slice.frames-cursor,size_t(std::llround(.003*rate))):0;
        current={values,slice,cursor};
    }
    if(current.cursor>=current.slice.frames) {
        previewSample.store(-1);
        return 0;
    }
    auto& previous=preview.previous;
    const BreakSliceReader reader(source,current.slice,current.values.playback.reverse,current.values.gain,current.values.pan);
    const BreakSliceReader oldReader(source,previous.slice,previous.values.playback.reverse,previous.values.gain,previous.values.pan);
    auto* left=buffer.getWritePointer(0);
    auto* right=buffer.getNumChannels()>1?buffer.getWritePointer(1):nullptr;
    const auto samples=int(std::min(current.slice.frames-current.cursor,size_t(buffer.getNumSamples())));
    for(int i=0;i<samples;++i) {
        auto [x,y]=reader.read(current.cursor++);
        if(preview.fadeRemaining>0) {
            const auto [oldX,oldY]=previous.cursor<previous.slice.frames?
                oldReader.read(previous.cursor++):std::pair<float,float>{};
            const auto blend=1.f-float(preview.fadeRemaining--)/float(preview.fadeLength);
            x=oldX+(x-oldX)*blend;y=oldY+(y-oldY)*blend;
        }
        left[i]=right?x:(x+y)*.5f;
        if(right) right[i]=y;
    }
    if(current.cursor>=current.slice.frames) previewSample.store(-1);
    return samples;
}
int Processor::mixSamplePreview(AudioBuffer<float>& buffer,double rate) {
    const auto slot=previewSample.load();
    if(slot<0 || !samplePreview) return 0;
    const auto& sample=*samplePreview;
    if(slot==breakPreviewSlot)
        return breakPreviewState?mixBreakPreview(buffer,rate,sample,*breakPreviewState):0;
    const auto& sourceRight=sample.right.empty()?sample.left:sample.right;
    const auto frames=sample.left.size();
    const double increment=sample.rate/rate;
    auto* left=buffer.getWritePointer(0);
    auto* right=buffer.getNumChannels()>1?buffer.getWritePointer(1):nullptr;
    int i=0;
    for(;i<buffer.getNumSamples() && samplePreviewCursor<double(frames);++i,samplePreviewCursor+=increment) {
        const auto frame=size_t(samplePreviewCursor);
        const auto fraction=float(samplePreviewCursor-double(frame));
        const auto following=std::min(frame+1,frames-1);
        const auto x=interpolateFrame(sample.left,frame,following,fraction);
        const auto y=interpolateFrame(sourceRight,frame,following,fraction);
        left[i]=right?x:(x+y)*.5f;
        if(right) right[i]=y;
    }
    if(samplePreviewCursor>=double(frames)) previewSample.store(-1);
    return slot>=firstTakePreviewSlot?i:0;
}
void Processor::processBlock(AudioBuffer<float>& b,MidiBuffer&) {
    ScopedNoDenormals denormals;
    b.clear();
    if(b.getNumChannels()==0) return;
    double bpm=0, ppq=0, barBeats=4., barStart=0.;
    bool timing=false, hostStopped=false;
    if(auto* h=getPlayHead()) if(auto pos=h->getPosition()) {
        hostStopped=!pos->getIsPlaying();
        if(auto t=pos->getBpm(); t && std::isfinite(*t) && *t>0) bpm=*t;
        if(auto q=pos->getPpqPosition(); q && std::isfinite(*q) && bpm>0 && !hostStopped) {
            ppq=*q; timing=true;
            if(auto sig=pos->getTimeSignature(); sig && sig->numerator>0 && sig->denominator>0)
                barBeats=4.*sig->numerator/sig->denominator;
            barStart=std::floor(ppq/barBeats)*barBeats;
            if(auto last=pos->getPpqPositionOfLastBarStart();last && std::isfinite(*last)) barStart=*last;
        }
    }
    hostBpm.store(bpm);
    const SpinLock::ScopedTryLockType l(audioGate);
    if(!l.isLocked()) return;
    const auto rate=hostRate.load();
    const int soloPreviewSamples=mixSamplePreview(b,rate);
    const auto generation=playGeneration.load();
    const auto canPlay=[&](const Clip& clip) {
        return clip.playGeneration==generation && (!clip.loopSamples || stepLaneEnabled->load()>.5f);
    };
    if(active && !canPlay(*active)) {
        active=nullptr;queued=false;fadeRemaining=0;laneTempoPhaseDelta=0.;laneHostClock={};playedSamples.store(-1);
    }
    auto schedule=[&]{
        if(active->take.lane.enabled) return laneLaunch(ppq);
        if(active->take.anchor>0.) return fillStart(ppq,barStart,barBeats,active->take.anchor*bpm/60.);
        return std::ceil((ppq-1.e-9)*4.)/4.;
    };
    if(playPending) {
        playPending=false;
        if(canPlay(*next)) {
            active=next.get();cursor=0;queued=active->sync && timing;
            boundary=queued?schedule():-1;previousPpq=ppq;queuedTempo=bpm;
            laneHostClock.nextPpq=ppq;
            audibleClip.store(active->id);playedSamples.store(queued?-2:0);
        }
    }
    if(!active) return;
    const bool syncLane=active->loopSamples && active->sync;
    const auto hostBeatPerSample=bpm/(60.*rate);
    auto& clock=laneHostClock;
    const auto hostMoved=[&] {
        return clock.needsSeek || std::abs(ppq-clock.nextPpq)>std::max(1.e-6,2.*hostBeatPerSample);
    };
    int startIndex=0;
    bool launchedOnHost=false;
    if(queued) {
        // A pending host launch must not turn into an audition when transport stops.
        if(syncLane && !timing) {clock.needsSeek=true;return;}
        if(timing) {
            const double blockBeats=b.getNumSamples()*hostBeatPerSample;
            if(syncLane?hostMoved():ppq+1.e-7<previousPpq || ppq-previousPpq>std::max(.20,blockBeats*5.) ||
              (active->take.anchor>0. && std::abs(bpm-queuedTempo)>.001)) boundary=schedule();
            clock.needsSeek=false;
            clock.nextPpq=ppq+blockBeats;
            previousPpq=ppq;queuedTempo=bpm;
            startIndex=int(std::clamp(std::llround((boundary-ppq)*60.*rate/bpm),0LL,static_cast<long long>(b.getNumSamples())));
            if(startIndex==b.getNumSamples()) return;
            launchedOnHost=syncLane;
        }
        queued=false;
    }
    const PlaybackAudio audio(*active,rate);
    if(syncLane) {
        clock.paused=hostStopped && clock.tracking;
        if(timing) {
            const auto framesPerBeat=active->take.rate*60./active->take.laneBpm;
            if(launchedOnHost || !clock.tracking) {
                // A queued launch starts on the requested grid. An existing free
                // audition (or newly enabled Sync) can join without losing its phase.
                clock.originPpq=launchedOnHost?boundary:ppq-cursor/framesPerBeat;
                clock.tracking=true;
            } else if(hostMoved()) {
                cursor=audio.seek((ppq-clock.originPpq)*framesPerBeat);
                laneTempoPhaseDelta=0.;
                fadeRemaining=0; // Do not mix audio from the old DAW position.
            }
            clock.needsSeek=false;
            clock.nextPpq=ppq+b.getNumSamples()*hostBeatPerSample;
            const auto delta=std::clamp(bpm,30.,320.)-active->take.laneBpm;
            if(std::abs(delta)>=hostTempoThreshold)
                laneTempoPhaseDelta+=(b.getNumSamples()-startIndex)*delta/(60.*rate);
        } else if(clock.tracking) {
            clock.needsSeek=true;
            if(hostStopped) return; // Leave the phase visible, but do not advance or sound.
        }
    }
    std::optional<PlaybackAudio> fade;
    if(fadeRemaining>0) fade.emplace(*fadingLane,rate);
    auto* left=b.getWritePointer(0);
    auto* right=b.getNumChannels()>1?b.getWritePointer(1):nullptr;
    for(int i=startIndex;i<b.getNumSamples();++i) {
        if(!audio.loop && cursor>=double(audio.frames)) break;
        auto frame=audio.read(cursor);
        if(fadeRemaining>0) {
            const auto old=fade->read(fadeCursor);
            const auto wet=1.f-float(fadeRemaining--)/float(fadeLength);
            frame.left=old.left+(frame.left-old.left)*wet;
            frame.right=old.right+(frame.right-old.right)*wet;
        }
        if(i>=soloPreviewSamples) {
            left[i]=mixSaturated(left[i],right?frame.left:(frame.left+frame.right)*.5f);
            if(right) right[i]=mixSaturated(right[i],frame.right);
        }
    }
    if(!audio.loop && cursor>=double(audio.frames)) {
        active=nullptr;playedSamples.store(-1);
    } else playedSamples.store(audio.loop?int(size_t(cursor)%audio.loop):int(cursor));
}
void Processor::getStateInformation(MemoryBlock& m) {
    SampleAssignments samples;
    SampleAssignment take;
    StoredRackBreak rack;
    LanePresetSelection selection;
    {ScopedLock lock(meta);samples=imported;take=breakTake;rack=breakRack;selection=lanePreset;}
    if(auto xml=state.copyState().createXml()) {
        if(selection.name.isNotEmpty()) {
            auto* preset=xml->createNewChildElement("LANE_PRESET");
            preset->setAttribute("name",selection.name);
            preset->setAttribute("factory",selection.factoryIndex>=0);
        }
        appendSamples(*xml,samples);
        appendBreakTake(*xml,take);
        appendRackBreak(*xml,rack);
        copyXmlToBinary(*xml,m);
    }
}
void Processor::setStateInformation(const void* b,int n) {
    if(n<=0 || n>maxPresetBytes) return;
    if(auto xml=getXmlFromBinary(b,n)) if(xml->hasTagName(state.state.getType())) {
        BreakWave takeWave;
        auto take=readBreakTake(*xml,takeWave);
        auto rack=readRackBreak(*xml);
        if(!take || !rack || (take->audio && rack->rack)) {
            const ScopedLock lock(meta);error="Could not restore the embedded Break audio.";
            return;
        }
        xml->deleteAllChildElementsWithTagName(breakTakeTag);
        xml->deleteAllChildElementsWithTagName(breakRackTag);
        SampleAssignments samples;
        String sampleError;
        if(auto* assets=xml->getChildByName(sampleAssetsTag)) {
            auto restored=readSamples(*assets);
            if(!restored) {
                const ScopedLock lock(meta);error="Could not restore the embedded samples.";
                return;
            }
            samples=std::move(*restored);
            xml->removeChildElement(assets,true);
        } else for(int i=0;i<types;++i) {
            const auto path=xml->getStringAttribute("sample"+String(i));
            if(path.isEmpty() || !File::isAbsolutePath(path)) continue;
            const auto file=File(path);
            if(auto sample=readSampleFile(file)) {
                samples.materials[size_t(i)].samples[factorySampleCount]=std::move(*sample);
                samples.materials[size_t(i)].selected=factorySampleCount;
            }
            else sampleError="Could not find or read "+file.getFileName()+".";
        }
        for(int i=0;i<types;++i) xml->removeAttribute("sample"+String(i));
        LanePresetSelection selection;
        if(auto* preset=xml->getChildByName("LANE_PRESET")) {
            selection.name=preset->getStringAttribute("name").substring(0,255);
            if(preset->getBoolAttribute("factory"))
                for(size_t i=0;i<std::size(factoryLaneNames);++i)
                    if(selection.name==factoryLaneNames[i]) {selection.factoryIndex=int(i);break;}
            xml->removeChildElement(preset,true);
        }
        auto saved=ValueTree::fromXml(*xml);
        auto restoreMissing=[&](const String& id) { if(!saved.getChildWithProperty("id",id).isValid()) {
            if(auto* param=state.getParameter(id)) {
                ValueTree restored("PARAM");
                restored.setProperty("id",id,nullptr);
                // Projects that predate the mode selectors used the fixed Free Table.
                const StringRef paramId(id);
                const bool legacyTableMode=paramId==StringRef("steplane") || paramId==StringRef("breaktable");
                const auto initial=legacyTableMode?0.f:param->convertFrom0to1(param->getDefaultValue());
                restored.setProperty("value",initial,nullptr);
                saved.appendChild(restored,nullptr);
            }
        }};
        restoreMissing(independentFreeTable);
        forEachSharedTableParameter([&](const char* id){restoreMissing(freeTableParameterId(id));});
        for(auto* id:kGlitchIds) restoreMissing(id);
        restoreMissing(kLaneFxBypass);restoreMissing(kFreeFxBypass);
        for(auto* id:kBreakIds) restoreMissing(id);
        for(auto* id:kRackBallMaterialIds) restoreMissing(id);
        for(auto* id:kFillIds) restoreMissing(id);
        for(auto* id:kPlayIds) restoreMissing(id);
        for(const auto& target:kTargetIds) for(auto* id:target) restoreMissing(id);
        restoreMissing("palette");restoreMissing("palblend");restoreMissing("revstyle");restoreMissing("impactui");
        restoreMissing("steplane");restoreMissing("lanecount");restoreMissing("lanediv");restoreMissing("lanetone");
        for(auto* id:extraLaneGridIds) restoreMissing(id);
        restoreMissing("laneswing");restoreMissing("lanelocks");restoreMissing("lanehandoff");
        restoreMissing(breakEndId);
        for(auto* id:kBreakSettingIds) restoreMissing(id);
        restoreMissing("laneroll");restoreMissing("exportstart");
        for(auto* id:kLaneStepIds) restoreMissing(id);
        for(auto* id:kLanePitchIds) restoreMissing(id);
        for(auto* id:kLaneGainIds) restoreMissing(id);
        for(auto* id:kLanePanIds) restoreMissing(id);
        for(auto* id:kLanePaletteIds) restoreMissing(id);
        for(auto* id:kLaneRhythmIds) restoreMissing(id);
        for(auto* id:kLaneFxIds) restoreMissing(id);
        for(auto* id:kLaneMixIds) restoreMissing(id);
        for(auto* id:kLaneReverseIds) restoreMissing(id);
        forEachLanePresetDrumId(restoreMissing);
        forEachLaneMixerId(restoreMissing);
        state.replaceState(saved);
        {
            const ScopedLock lock(meta);
            imported=std::move(samples);
            lanePreset=std::move(selection);
            invalidateBreakImport();
            breakTake=std::move(*take);breakTakeWave=takeWave;breakTakeId=0;
            breakRack=std::move(*rack);++breakSourceEpoch;
            laneUndo.reset();
            error=std::move(sampleError);
            laneEditRevision.fetch_add(1,std::memory_order_relaxed);
        }
    }
}
AudioProcessorEditor* Processor::createEditor() {return new Editor(*this);}
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {return new rb::Processor();}
