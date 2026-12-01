#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"
#include "ClubGame.h"
#include <optional>

namespace rb {
inline constexpr const char* kGlitchIds[]={"stutter","reverse","crush","ring","fxmix","chance","repeats","fxstep","crushamt","ringhz"};
inline constexpr const char* kLaneFxBypass="lanefxbypass";
inline constexpr const char* kFreeFxBypass="freefxbypass";
inline constexpr const char* kBreakIds[]={"breaktable","balls","couple","coupleamt","friction"};
inline constexpr const char* kRackBallMaterialIds[rackBallLimit]={
    "rackmat01","rackmat02","rackmat03","rackmat04","rackmat05","rackmat06","rackmat07","rackmat08","rackmat09","rackmat10","rackmat11",
    "rackmat12","rackmat13","rackmat14","rackmat15","rackmat16","rackmat17","rackmat18","rackmat19","rackmat20","rackmat21"};
inline constexpr const char* kCouplingLabels[]={"Mix","AM","Ring","FM"};
inline constexpr const char* kPocketSound="railpocketsound";
inline constexpr const char* kPlayIds[]={"callpocket","target","groove","groovemix","keymode","keyroot","keyscale","bag0x","bag0y","bag1x","bag1y","bag2x","bag2y",kPocketSound};
inline constexpr const char* kGrooveLabels[]={"Natural","Syncopation","Triplet","Swing"};
inline constexpr const char* kNoteLabels[]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
inline constexpr const char* kScaleLabels[]={"Root + Fifth","Major","Natural Minor","Minor Pentatonic"};
inline constexpr const char* kBagLabels[]={"CUT","RING","SUCK"};
inline constexpr const char* kBagAxes[3][2]={{"bag0x","bag0y"},{"bag1x","bag1y"},{"bag2x","bag2y"}};
inline constexpr int kTargetMinSize=50,kTargetMaxSize=200;
inline constexpr const char* kTargetIds[pads.size()][4]={
    {"pad0x","pad0y","pad0through","pad0size"},{"pad1x","pad1y","pad1through","pad1size"},
    {"pad2x","pad2y","pad2through","pad2size"},{"pad3x","pad3y","pad3through","pad3size"},
    {"pad4x","pad4y","pad4through","pad4size"},{"pad5x","pad5y","pad5through","pad5size"}
};
inline constexpr const char* kFillIds[]={"fill","accent","glass","prism","pocket","fillbeats","density"};
inline constexpr const char* kFillLabels[]={"1/2 beat","1 beat","2 beats","4 beats"};
inline constexpr const char* kLaneStepIds[]={"lane01","lane02","lane03","lane04","lane05","lane06","lane07","lane08",
    "lane09","lane10","lane11","lane12","lane13","lane14","lane15","lane16"};
inline constexpr const char* kLanePitchIds[]={"lanepitch01","lanepitch02","lanepitch03","lanepitch04","lanepitch05","lanepitch06","lanepitch07","lanepitch08","lanepitch09","lanepitch10","lanepitch11","lanepitch12","lanepitch13","lanepitch14","lanepitch15","lanepitch16"};
inline constexpr const char* kLaneGainIds[]={"lanegain01","lanegain02","lanegain03","lanegain04","lanegain05","lanegain06","lanegain07","lanegain08","lanegain09","lanegain10","lanegain11","lanegain12","lanegain13","lanegain14","lanegain15","lanegain16"};
inline constexpr const char* kLanePanIds[]={"lanepan01","lanepan02","lanepan03","lanepan04","lanepan05","lanepan06","lanepan07","lanepan08","lanepan09","lanepan10","lanepan11","lanepan12","lanepan13","lanepan14","lanepan15","lanepan16"};
inline constexpr const char* kLanePaletteIds[]={"lanebank01","lanebank02","lanebank03","lanebank04","lanebank05","lanebank06","lanebank07","lanebank08",
    "lanebank09","lanebank10","lanebank11","lanebank12","lanebank13","lanebank14","lanebank15","lanebank16"};
inline constexpr const char* kLaneRhythmIds[]={"lanerhythm01","lanerhythm02","lanerhythm03","lanerhythm04","lanerhythm05","lanerhythm06","lanerhythm07","lanerhythm08",
    "lanerhythm09","lanerhythm10","lanerhythm11","lanerhythm12","lanerhythm13","lanerhythm14","lanerhythm15","lanerhythm16"};
inline constexpr const char* kLaneFxIds[]={"lanefx01","lanefx02","lanefx03","lanefx04","lanefx05","lanefx06","lanefx07","lanefx08","lanefx09","lanefx10","lanefx11","lanefx12","lanefx13","lanefx14","lanefx15","lanefx16"};
inline constexpr const char* kLaneMixIds[]={"lanemix01","lanemix02","lanemix03","lanemix04","lanemix05","lanemix06","lanemix07","lanemix08","lanemix09","lanemix10","lanemix11","lanemix12","lanemix13","lanemix14","lanemix15","lanemix16"};
inline constexpr const char* kLaneReverseIds[]={"lanerev01","lanerev02","lanerev03","lanerev04","lanerev05","lanerev06","lanerev07","lanerev08","lanerev09","lanerev10","lanerev11","lanerev12","lanerev13","lanerev14","lanerev15","lanerev16"};
inline constexpr const char* kBreakIn="lanebreakin", *kBreakOut="lanebreakout",
                           *kBreakSpeed="lanebreakspeed", *kBreakReverse="lanebreakreverse";
inline constexpr const char* kBreakMute="lanebreakmute";
inline constexpr const char* kBreakGain="lanebreakgain", *kBreakPan="lanebreakpan";
inline constexpr const char* kBreakSettingIds[]{kBreakIn,kBreakOut,kBreakSpeed,kBreakReverse,kBreakMute,kBreakGain,kBreakPan};
inline constexpr const char* kDrumIds[]{"drumkick","drumsnare","drumhat","drumpercussion"};
inline constexpr const char* kDrumLabels[]{"KICK","SNARE","HAT","PERC"};
inline constexpr const char* kLaneGroupMixIds[]{"lanemute","lanesolo"};
inline constexpr const char* kDrumGroupMixIds[]{"drumsmute","drumssolo"};
inline constexpr const char* kLaneMaterialMixIds[types][2]={
    {"glassmute","glasssolo"},{"woodmute","woodsolo"},{"ironmute","ironsolo"},
    {"ceramicmute","ceramicsolo"},{"rubbermute","rubbersolo"}
};
inline constexpr const char* kDrumRowMixIds[4][2]={
    {"kickmute","kicksolo"},{"snaremute","snaresolo"},{"hatmute","hatsolo"},{"percmute","percsolo"}
};
inline constexpr const char* kStepLabels[]={"1/8","1/16","1/32","1/64","1/128"};
struct Clip {
    Take take;
    juce::File file;
    int id=0;
    bool sync=true;
    uint64_t playGeneration=0;
    uint64_t laneRevision=0;
    size_t loopSamples=0;
    size_t visualFrames=0;
    std::array<std::vector<float>,2> loopAudio;
};
struct PlaybackSnapshot {
    std::shared_ptr<const Clip> clip;
    int cursor=-1;
    bool hostPaused=false;
};
struct ClubReplay {
    std::shared_ptr<const Clip> clip;
    ClubRound before,after;
    std::vector<ClubMark> marks;
    double winTime=-1.;
};
struct Capture {
    juce::File file;
    int id=0, hits=0;
    double seconds=0;
    std::array<float,144> wave{};
    juce::File trimmedFile;
    double trimSeconds=0;
    int sourceClip=0;
    double gridPadSeconds=0.;
    juce::File exportFile(bool trim) const {return trim?trimmedFile:file;}
};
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
struct FactoryLane;
struct LanePresetSelection {
    juce::String name;
    int factoryIndex=-1;
};
class Processor final : public juce::AudioProcessor, private juce::AudioProcessorValueTreeState::Listener, private juce::Timer {
public:
    Processor();
    ~Processor() override;
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    juce::AudioProcessorValueTreeState state;
    bool fire(bool random, uint32_t seed=0, bool reroll=false);
    bool powerBreak();
    bool shootClub(double angle,double power);
    bool canShootClub() const;
    bool resetClub();
    ClubRound currentClub() const {juce::ScopedLock l(meta);return club;}
    int clubPersonalBest() const {juce::ScopedLock l(meta);return clubBest;}
    std::shared_ptr<const ClubReplay> latestClub() const {juce::ScopedLock l(meta);return clubReplay;}

    bool rollPattern(uint32_t seed,int face);
    bool rotateLanePattern(int direction);
    bool saveLane();
    bool loadFactoryLane(int index);
    bool loadInitLane();
    bool setBreakTake(int captureId);
    enum class BreakImportStatus { inactive, loading, applied, failed };
    uint64_t requestBreakTakeImport(int captureId);
    BreakImportStatus pollBreakTakeImport(uint64_t ticket);
    void cancelBreakTakeImport(uint64_t ticket);
    void clearGeneratedBreak();
    bool regenerateBreakRack();
    bool claimStartupUpdateCheck() noexcept {return !startupUpdateCheckClaimed.exchange(true);}
    std::pair<int,juce::String> breakTakeSelection() const;
    Ref breakTakeAudio() const;
    BreakWave breakTakeWaveform() const;
    BreakWave breakRackWave(bool fromImpact) const;
    juce::String serialiseLanePreset() const;
    bool loadLanePreset(const juce::String& xml,const juce::String& name="User Preset");
    bool saveLanePreset(const juce::File& target);
    LanePresetSelection currentLanePreset() const {juce::ScopedLock lock(meta);return lanePreset;}
    static constexpr int maxPresetBytes=720*1024*1024;
    bool undoRoll();
    bool canUndoRoll() const {juce::ScopedLock l(meta);return laneUndo.has_value();}
    void toggleLaneLock(int i);
    uint16_t laneLocks() const {return uint16_t(get("lanelocks"));}
    void setLaneGain(int slot,float db);
    void clearLaneSlot(int slot);
    void moveTarget(size_t index,V position);
    void resizeTarget(size_t index,int percent);
    bool resetFreeTable();
    void clearGlobalFx();
    bool usesIndependentFreeTableSettings() const;
    juce::String modeParameterId(const char* id) const;
    double getModeParameter(const char* id) const {return get(modeParameterId(id));}
    void setModeParameter(const char* id,float value) {set(modeParameterId(id),value);}
    void stop();
    bool toggleTakePreview(int id);
    int previewingTake() const;
    int takePreviewPosition();
    void toggleMaterialPreview(int material);
    void toggleDrumPreview(int row);
    void toggleBreakPreview();
    int previewingMaterial() const;
    int previewingDrum() const;
    bool previewingBreak() const;
    void loadSample(int material, juce::File);
    void loadMaterialSample(int material,int slot,const juce::File&);
    void selectMaterialSlot(int material,int slot);
    int selectedMaterialSlot(int material) const;
    void loadDrumSample(int row, juce::File);
    juce::String materialLabel(int m) const;
    juce::String drumSampleLabel(int row) const;
    juce::String errorText() const { juce::ScopedLock l(meta); return error; }
    std::shared_ptr<const Clip> latest() const;
    std::optional<PlaybackSnapshot> playbackSnapshot();
    std::vector<Capture> history() const;
    size_t takeCount() const;
    std::atomic<bool> busy{false};
    std::atomic<int> audibleClip{0}, playedSamples{-1};
    double tempo() const { return hostBpm.load(); }
    double get(juce::StringRef id) const { return state.getRawParameterValue(id)->load(); }
    void set(juce::StringRef id,float v);
    int laneStepCount() const;
    void setLaneStepCount(int count);
    void setLaneDivision(int division);
    Params params() const;
    void prepareToPlay(double, int) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&,juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override {return true;}
    const juce::String getName() const override {return "Fun Billiards";}
    bool acceptsMidi() const override {return true;}
    bool producesMidi() const override {return false;}
    bool isMidiEffect() const override {return false;}
    double getTailLengthSeconds() const override {return 19;}
    int getNumPrograms() override {return 1;}
    int getCurrentProgram() override {return 0;}
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override {return {};}
    void changeProgramName(int,const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*,int) override;
private:
    bool applyBuiltInLane(const FactoryLane&,LanePresetSelection);
    const std::atomic<float>* const stepLaneEnabled;
    struct LaneGridParameters {
        const std::atomic<float> *count,*extraCount,*division,*extraDivision,*swing,*start,*end;
    };
    const LaneGridParameters laneGridParameters;
    void readLaneGrid(LaneSettings&) const;
    struct BreakPreviewParameters {
        const std::atomic<float> *in,*out,*speed,*reverse,*gain,*pan,*sync,*manualBpm;
    };
    const BreakPreviewParameters breakPreviewParameters;
    Bank bank{}, synthBank{}, textureBank{};
    SampleAssignments imported{};
    SampleAssignment breakTake;
    BreakWave breakTakeWave;
    StoredRackBreak breakRack;
    int breakTakeId=0;
    uint64_t breakSourceEpoch=0;
    struct BreakImport {
        uint64_t ticket=0,sourceEpoch=0;
        int captureId=0;
        std::atomic<bool> cancelled{false},ready{false};
        SampleAssignment sample;
        BreakWave wave;
        juce::String error;
    };
    uint64_t nextBreakImport=0;
    std::shared_ptr<BreakImport> breakImport;
    void invalidateBreakImport(); // caller holds meta
    SampleAssignment installBreakTake(SampleAssignment,BreakWave,int); // caller holds meta
    mutable juce::CriticalSection meta;
    juce::String error;
    std::shared_ptr<const Clip> lastClip;
    std::vector<Capture> captures;
    std::optional<LaneSettings> laneUndo;
    LanePresetSelection lanePreset;
    ClubRound club=newClubRound();
    std::shared_ptr<const ClubReplay> clubReplay;
    int clubSerial=0,clubBest=0;
    void applyLaneRoll(const LaneSettings&,const LaneSettings&,int count);
    void restoreParameterDefault(juce::StringRef id);
    juce::File session;
    juce::ThreadPool pool{1};
    juce::ThreadPool breakImportPool{1};
    std::atomic<double> hostRate{48000}, hostBpm{0};
    int serial=0;
    int captureSerial=0;
    juce::SpinLock audioGate;
    std::shared_ptr<const Clip> next; // owned and modified only off the audio thread
    const Clip* active=nullptr; // protected by audioGate; lifetime pinned in next
    bool playPending=false;
    double cursor=0, boundary=-1, previousPpq=0, queuedTempo=0;
    double laneTempoPhaseDelta=0.; // Beats gained or lost while a tempo render is pending.
    struct LaneHostClock {
        bool tracking=false, needsSeek=false, paused=false;
        double originPpq=0., nextPpq=0.;
    } laneHostClock;
    bool queued=false;
    std::shared_ptr<const Clip> fadingLane; // retained until it can be released off the audio thread
    double fadeCursor=0.;
    int fadeLength=0, fadeRemaining=0;
    std::atomic<uint64_t> playGeneration{0};
    std::atomic<uint64_t> laneEditRevision{0};
    std::atomic<bool> laneRefreshPending{false};
    std::atomic<bool> breakRackDirty{false};
    std::atomic<bool> startupUpdateCheckClaimed{false};
    std::atomic<uint64_t> samplePreviewGeneration{0};
    std::atomic<int> previewSample{-1};
    Ref samplePreview; // retained off the audio thread under audioGate
    double samplePreviewCursor=0.;
    struct BreakPreviewValues {
        BreakPlayback playback;
        double gain=0.;
        int pan=0;
        std::optional<size_t> windowFrames;
        bool operator==(const BreakPreviewValues& other) const {
            return playback==other.playback && gain==other.gain && pan==other.pan && windowFrames==other.windowFrames;
        }
    };
    struct BreakPreviewStream {
        BreakPreviewValues values;
        BreakSlice slice{};
        size_t cursor=0;
    };
    struct BreakPreviewState {
        LaneSettings lane;
        bool fromTake;
        size_t impactStart;
        BreakPreviewStream current{},previous{};
        size_t fadeRemaining=0,fadeLength=0;
    };
    std::optional<BreakPreviewState> breakPreviewState;
    int mixSamplePreview(juce::AudioBuffer<float>&,double);
    int mixBreakPreview(juce::AudioBuffer<float>&,double,const Sample&,BreakPreviewState&);
    enum class PreviewRequest { toggle, restartIfPlaying };
    std::optional<uint64_t> beginSamplePreview(int slot,PreviewRequest request=PreviewRequest::toggle);
    void publishSamplePreview(uint64_t generation,Ref,std::optional<BreakPreviewState> = {});
    void prepareRackPreview(int slot,PreviewRequest request);
    Custom selectedMaterialAudio(Params&) const;
    struct RenderSources {
        Custom materials;
        DrumSamples drums;
        Ref breakAudio;
        std::shared_ptr<const RackBreak> rack;
    };
    RenderSources snapshotRenderSources(Params&) const; // caller holds meta
    Take renderWithSources(Params,double,RenderSources,const Scene*,uint64_t);
    StoredRackBreak renderStoredRackBreak(Params,const Custom&,double rate,unsigned materials) const;
    std::shared_ptr<const RackBreak> generateRackBreak(Params,const Custom&,double rate,unsigned materials,uint64_t sourceEpoch);
    Take renderTake(Params,double rate,const Scene* locked=nullptr,uint64_t sourceEpoch=0);
    bool publishPlayback(std::shared_ptr<const Clip>,bool replaceLane=false);
    std::shared_ptr<const Clip> runningLane();
    enum class LaneRender { start, replace, refresh };
    bool queueLanePlayback(uint32_t seed,LaneRender);
    void parameterChanged(const juce::String&,float) override;
    void timerCallback() override;
    Capture writeCapture(const Take&,int sourceClip);
};
}
