#include "SampleAssets.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <cstring>
#include <limits>

namespace rb::assets {
using namespace juce;
constexpr double maxSampleRate=384000.;
constexpr double maxTakeRate=192000.;
constexpr int sampleSeconds=3;
constexpr int rackBreakSeconds=20; // Includes cue travel and the longest rendered FX tail.
// Six quarter notes per dotted whole step at 30 BPM, plus legacy rack/FX tails.
constexpr int breakTakeSeconds=maxLaneSteps*6*2+rackBreakSeconds;
constexpr int sampleHeaderBytes=16;
constexpr size_t sampleCodecBlockFrames=4096;

String encodeSample(const Sample& sample,const CancelSampleRead& cancelled) {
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
static Ref decodeSample(const String& encoded,int seconds=sampleSeconds,double maxRate=maxSampleRate) {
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
static std::optional<SampleAssignment> readSample(const File& file,int seconds,double maxRate,
                                                  bool* tooLong,const CancelSampleRead& cancelled) {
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
std::optional<SampleAssignment> readSampleFile(const File& file) {
    return readSample(file,sampleSeconds,maxSampleRate,nullptr,{});
}
PreparedBreakTake readCapturedBreakTake(const File& file,int captureId,const CancelSampleRead& cancelled) {
    try {
        bool tooLong=false;
        auto sample=readSample(file,breakTakeSeconds,maxTakeRate,&tooLong,cancelled);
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
bool canEmbedBreakTake(const SampleAssignment& take,const SampleAssignments& samples,
                       const SampleAssignment* replace,size_t replacementBytes) {
    if(!take.audio) return true;
    auto bytes=take.encodedBytes;
    const auto add=[&](const SampleAssignment& slot) {
        bytes+=(&slot==replace?replacementBytes:slot.encodedBytes);
    };
    for(const auto& row:samples.materials) for(const auto& slot:row.samples) add(slot);
    for(const auto& slot:samples.drums) add(slot);
    // Asset data are Base64 (never XML-escaped). Reserve room for parameter XML,
    // names, tags and the host-state wrapper, without increasing the existing cap.
    return bytes<=size_t(maxStateBytes)-1024*1024;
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
} // namespace rb::assets
