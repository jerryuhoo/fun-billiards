#pragma once
#include <juce_core/juce_core.h>
#include <functional>
#include "Engine.h"

namespace rb {
struct SampleAssignment {
    Ref audio;
    juce::String name, encoded;
    size_t encodedBytes=0;
};
struct MaterialSamples {
    std::array<SampleAssignment,materialSlotCount> samples;
    int selected=-1;
};
struct SampleAssignments {
    std::array<MaterialSamples,types> materials;
    std::array<SampleAssignment,drumRows> drums;
};
struct StoredRackBreak {
    std::shared_ptr<const RackBreak> rack;
    juce::String encoded;
};
namespace assets {
inline constexpr int maxStateBytes=720*1024*1024;
inline constexpr auto sampleAssetsTag="SAMPLE_ASSETS";
inline constexpr auto breakTakeTag="BREAK_TAKE";
inline constexpr auto breakRackTag="BREAK_RACK";
inline constexpr auto breakTakeStorageError="The Break Take and user samples exceed the project storage limit.";
using CancelSampleRead=std::function<bool()>;
struct PreparedBreakTake {
    SampleAssignment sample;
    BreakWave wave;
    juce::String error;
};

juce::String encodeSample(const Sample&,const CancelSampleRead& cancelled={});
std::optional<SampleAssignment> readSampleFile(const juce::File&);
PreparedBreakTake readCapturedBreakTake(const juce::File&,int captureId,const CancelSampleRead& cancelled={});
bool canEmbedBreakTake(const SampleAssignment&,const SampleAssignments&,
                       const SampleAssignment* replace=nullptr,size_t replacementBytes=0);
void appendSamples(juce::XmlElement&,const SampleAssignments&);
std::optional<SampleAssignments> readSamples(const juce::XmlElement&);
void appendBreakTake(juce::XmlElement&,const SampleAssignment&);
std::optional<SampleAssignment> readBreakTake(const juce::XmlElement&,BreakWave&);
void appendRackBreak(juce::XmlElement&,const StoredRackBreak&);
std::optional<StoredRackBreak> readRackBreak(const juce::XmlElement&);
} // namespace assets
} // namespace rb
