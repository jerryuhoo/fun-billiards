#pragma once
#include "Plugin.h"
#include <utility>

namespace rb {
class Editor final : public juce::AudioProcessorEditor, private juce::Timer,
                     private juce::DragAndDropContainer, public juce::FileDragAndDropTarget, public juce::TextDragAndDropTarget {
public:
    explicit Editor(Processor&);
    ~Editor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    bool keyPressed(const juce::KeyPress&) override;
    bool isInterestedInFileDrag(const juce::StringArray&) override;
    void filesDropped(const juce::StringArray&,int,int) override;
    void fileDragEnter(const juce::StringArray&,int,int) override;
    void fileDragMove(const juce::StringArray&,int,int) override;
    bool isInterestedInTextDrag(const juce::String&) override;
    void textDragEnter(const juce::String&,int,int) override;
    void textDragMove(const juce::String&,int,int) override;
    void textDragExit(const juce::String&) override;
    void textDropped(const juce::String&,int,int) override;
    void fileDragExit(const juce::StringArray&) override;
private:
    struct Theme final : juce::LookAndFeel_V4 {
        Theme();
        void drawButtonBackground(juce::Graphics&,juce::Button&,const juce::Colour&,bool,bool) override;
        void drawButtonText(juce::Graphics&,juce::TextButton&,bool,bool) override;
        void drawComboBox(juce::Graphics&,int,int,bool,int,int,int,int,juce::ComboBox&) override;
        juce::Font getComboBoxFont(juce::ComboBox&) override;
        void positionComboBoxText(juce::ComboBox&,juce::Label&) override;
        void drawPopupMenuBackground(juce::Graphics&,int,int) override;
        void drawPopupMenuItem(juce::Graphics&,const juce::Rectangle<int>&,bool,bool,bool,bool,bool,
            const juce::String&,const juce::String&,const juce::Drawable*,const juce::Colour*) override;
        void getIdealPopupMenuItemSize(const juce::String&,bool,int,int&,int&) override;
        int getPopupMenuBorderSize() override {return 6;}
        juce::Label* createSliderTextBox(juce::Slider&) override;
        void drawLabel(juce::Graphics&,juce::Label&) override;
        void drawLinearSlider(juce::Graphics&,int,int,int,int,float,float,float,juce::Slider::SliderStyle,juce::Slider&) override;
        void drawToggleButton(juce::Graphics&,juce::ToggleButton&,bool,bool) override;
    } theme;
    struct Knob {
        juce::Label label;
        juce::Slider slide;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach;
    };
    Processor& proc;
    std::array<Knob,7> knobs;
    juce::Component fxBody;
    juce::Viewport fxViewport;
    std::array<Knob,5> fxKnobs;
    std::array<juce::ToggleButton,4> fxToggle;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>,4> fxAttachments;
    juce::Label stepLabel;
    juce::ComboBox stepMenu;
    juce::Label fxSharedLabel, fxReverseLabel, fxCellMixLabel, fxAllHint;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> stepAttach;
    juce::TextButton gameplayTab{"GAMEPLAY"}, effectsTab{"EFFECTS"};
    juce::TextButton motionTab{"SHOT"}, impactTab{"IMPACT"}, glitchTab{"GLITCH"}, fxPreset{"LOAD PRESET"}, fxClear{"CLEAR"};
    juce::ToggleButton fxBypass{"BYPASS"};
    enum class Panel { motion, rack, play, impact, glitch, fill, laneFx, drums, laneBreak };
    juce::TextButton laneControlsHeading{"02   /   CONTROLS"}, sampleRackHeading{"03   /   SAMPLE RACK"}, laneFxTab{"FX"};
    bool sampleRackExpanded=true;
    void setSampleRackExpanded(bool expanded);
    void updateSampleRack();
    void updateFxControls();
    void layoutFxControls();
    void bindModeControls();
    std::optional<bool> boundToFreeTable;
    juce::TextButton playTab{"POCKETS"};
    juce::ToggleButton callPocket{"CALL YOUR POCKET"}, pocketSound{"POCKET SOUND"}, keyMode{"KEY MODE"};
    std::array<juce::TextButton,3> bagButtons;
    juce::ComboBox groove, root, scale;
    juce::Label grooveLabel;
    Knob grooveStrength;
    using BAttach=juce::AudioProcessorValueTreeState::ButtonAttachment;
    using CAttach=juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    std::unique_ptr<BAttach> callAttach,pocketSoundAttach,keyAttach;
    std::unique_ptr<CAttach> grooveAttach,rootAttach,scaleAttach;
    int draggingBag=-1;
    juce::Image tableTexture, laneTexture;
    class Settings;
    std::unique_ptr<Settings> settings;
    juce::TextButton settingsButton;
    void setSettingsVisible(bool visible);
    juce::ComboBox reverseTiming;
    std::unique_ptr<CAttach> reverseAttach;
    std::vector<float> uiParams;
    double lastUiTempo=-1;
    int lastUiCursor=-999;
    bool lastUiHostPaused=false;
    std::array<juce::ToggleButton,5> fillSwitch;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>,5> fillSwitchAttach;
    juce::TextButton fillTab{"FILL"}, glassShot{"GLASS SUCK-IN"}, reroll{"REROLL TONE"};
    juce::ComboBox fillBeats;
    juce::Label fillBeatsLabel;
    Knob fillDensity;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> fillBeatsAttach;
    Panel panel=Panel::motion, freePage=Panel::motion, gameplayPage=Panel::motion, effectsPage=Panel::impact;
    std::array<Knob,3> rackKnobs;
    juce::TextButton rackTab{"TABLE"}, powerShot{"POWER BREAK"};
    juce::TextButton fixedTargets{"FIXED TARGETS"}, movingBalls{"MOVING BALLS"}, freeTableReset;
    juce::ComboBox targetPicker,rackMaterial;
    int selectedRackBall=-1;
    juce::Slider targetSize;
    juce::TextButton solidTarget{"SOLID"}, throughTarget{"PASS THROUGH"};
    int draggingTarget=-1;
    V targetDragOffset{};
    juce::Label couplingLabel;
    juce::ComboBox coupling;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> couplingAttach;
    void tab(Panel);
    void updateTempoControls();
    void updateTableControls(const Params&);
    juce::ToggleButton sync{"SYNC"}, shuffle{"SHUFFLE MATERIALS"};
    juce::Slider bpm;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> aSync,aShuffle;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> aBpm;
    struct DiceButton final : juce::TextButton {
        DiceButton():juce::TextButton("RANDOM SHOT") {}
        int result=5;
        double when=-1.;
        bool rolling() const {return when>=0.;}
        void roll(int);
        void tick();
        void paintButton(juce::Graphics&,bool,bool) override;
    } dice, fxDice;
    juce::TextButton shot{"FIRE"}, halt{"STOP"}, saveTake{"SAVE TAKE"}, older, newer;
    bool savingTake=false;
    std::array<juce::TextButton,types> samplePreviews, imports, reset;
    std::array<juce::TextButton,types> previousSample,nextSample;
    std::array<int,types> materialSlots{-1,-1,-1,-1,-1};
    struct DrumSampleButtons {juce::TextButton preview,load,restore;};
    std::array<DrumSampleButtons,drumRows> drumSampleButtons;
    struct EditorTooltips final : juce::TooltipWindow {
        explicit EditorTooltips(juce::Component& owner):juce::TooltipWindow(&owner,650) {}
        juce::String getTipFor(juce::Component& target) override {
            auto* owner=getParentComponent();
            return owner && owner->isParentOf(&target)?juce::TooltipWindow::getTipFor(target):juce::String{};
        }
    } tooltips{*this};
    juce::ComboBox palette;
    Knob paletteLayer;
    std::unique_ptr<CAttach> paletteAttach;
    struct DragButton final : juce::TextButton {
        std::function<void()> onDrag;
        bool sent=false;
        void mouseDown(const juce::MouseEvent& e) override {sent=false;juce::TextButton::mouseDown(e);}
        void mouseDrag(const juce::MouseEvent& e) override {
            if(!sent && e.getDistanceFromDragStart()>3 && e.mods.isLeftButtonDown()) {
                sent=true; if(onDrag) onDrag(); return;
            }
            if(!sent) juce::TextButton::mouseDrag(e);
        }
        void mouseUp(const juce::MouseEvent& e) override {
            if(sent) setState(buttonNormal);
            else juce::TextButton::mouseUp(e);
            sent=false;
        }
    };
    std::array<juce::TextButton,3> previews;
    std::array<DragButton,3> drags;
    std::unique_ptr<juce::FileChooser> chooser;
    std::shared_ptr<const Clip> active;
    std::shared_ptr<const Clip> playingClip;
    std::vector<Capture> captures;
    int page=0;
    bool hasPaintedHistory=false;
    double takeArrival=-1.;
    const Capture* row(int i) const;
    std::array<juce::String,types> captions;
    std::array<juce::String,drumRows> drumCaptions;
    juce::String status;
    bool aiming=false;
    juce::Point<float> aimOrigin{}, aimPosition{};
    struct TablePull { float initialAngle,initialForce; };
    std::optional<TablePull> tablePull;
    struct CueAim { double angle,power; };
    CueAim currentAim(double angle,double power) const;
    void beginAim(juce::Point<float>);
    void updateTablePull(juce::Point<float>);
    void finishTablePull(bool commit);
    bool pullingTable() const;
    void cancelAim();
    void timerCallback() override;
    void import(int);
    void loadSampleIntoSlot(int,const juce::File&,int variant=-1);
    void drag(int);
    bool tableShotPlaying() const;
    juce::Point<float> view(V) const;
    juce::TextButton tableMode{"FREE TABLE"}, laneMode{"STEP LANE"}, clubMode{"CLUB GAME"}, newRack{"NEW RACK"}, laneClear{"CLEAR"};
    bool clubOn=false;
    float clubAngle=0.,clubPower=.76f;
    ClubRound clubView;
    std::shared_ptr<const ClubReplay> clubReplay;
    void setClubMode(bool);
    void drawClub(juce::Graphics&);
    bool launch();
    juce::ComboBox laneCount, laneDivision, diceScope, handoff, exportStart;
    juce::ComboBox breakSource, breakEnd;
    juce::TextButton breakTab{"BREAK"}, breakButton{"BREAK OFF"}, breakRegenerate, breakPreview;
    juce::Slider breakIn, breakOut, breakSpeed;
    juce::ToggleButton breakReverse{"REVERSE"};
    DiceButton breakDice;
    std::pair<int,juce::String> shownBreakSource{-1,{}};
    size_t shownBreakCaptures=0;
    uint64_t breakTakeImportTicket=0;
    int loadingBreakTakeId=0;
    BreakWave shownBreakWave;
    enum class BreakHandle { move, start, end };
    struct BreakDrag {BreakHandle handle;float x;int start,end,count;};
    std::optional<BreakDrag> breakDrag;
    struct BreakSliceDrag {BreakHandle handle;float x;int in,out;};
    std::optional<BreakSliceDrag> breakSliceDrag;
    std::optional<BreakHandle> breakHandleAt(juce::Point<float>,const LaneSettings&) const;
    BreakHandle breakSliceHandleAt(float x) const;
    void dragBreak(float x);
    void dragBreakSlice(float x);
    void setBreakTrim(bool end,int value);
    void setBreakSlice(const LaneSettings&,int in,int out);
    void boundBreak(const LaneSettings&);
    void drawBreakSource(juce::Graphics&,const LaneSettings&);
    void updateBreakControls(const LaneSettings&);
    juce::ComboBox lanePresets, fxTarget, fxCellReverse, drumKitMenu;
    juce::TextButton previousPreset, nextPreset;
    int factoryPresetIndex=-1;
    void selectFactoryPreset(int index);
    void stepFactoryPreset(int direction);
    void showLoadedPreset(const juce::String& name,int factoryIndex);
    juce::ToggleButton drumMaster{"DRUMS ON"};
    struct MixButtons {
        juce::TextButton mute{"M"}, solo{"S"};
        std::unique_ptr<BAttach> muteAttach,soloAttach;
        void setVisible(bool visible) {mute.setVisible(visible);solo.setVisible(visible);}
        void setBounds(int x,int y,int width,int height) {
            mute.setBounds(x,y,width,height);solo.setBounds(x+width+4,y,width,height);
        }
    };
    MixButtons laneGroupMix, drumGroupMix;
    std::array<MixButtons,types> materialMixer;
    std::array<MixButtons,4> drumRowMixer;
    juce::TextButton clearDrumGrid{"CLEAR DRUMS"};
    juce::Slider drumVolume;
    std::unique_ptr<BAttach> drumMasterAttach;
    std::unique_ptr<CAttach> drumKitAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> drumVolumeAttach;
    void drawDrums(juce::Graphics&,const Params&);
    enum class DrumEdit { toggle, write, erase };
    struct DrumStroke {
        juce::Point<float> last;
        int steps;
        bool erase,dragging=false;
    };
    std::optional<DrumStroke> drumStroke;
    void beginDrumStroke(juce::Point<float>,int steps,bool erase);
    void dragDrumStroke(juce::Point<float>);
    void editDrumGrid(juce::Line<float>,int steps,DrumEdit);
    juce::TextButton fxCellGlobal{"USE GLOBAL"}, fxCellDry{"DRY"}, saveLanePreset;
    std::array<juce::ToggleButton,4> fxCellChips;
    juce::Slider fxCellMix;
    static constexpr int globalFxTarget=1, firstFxStep=2, allFxSteps=18;
    int selectedFxStep() const;
    void rollLaneFx();
    juce::String presetStatus;
    double presetStatusUntil=0.;
    void refreshCellFx(const LaneSettings&);
    void chooseLanePresetFile(bool save);
    juce::TextButton lockTool, undoDice{"UNDO ROLL"};
    juce::TextButton shiftLaneLeft, shiftLaneRight;
    void shiftLanePattern(int direction);
    std::unique_ptr<CAttach> diceScopeAttach, exportStartAttach;
    void showLaneControls(bool);
    bool relayShowing=false;
    int hoverSlot=-1, dropSample=-1;
    int sampleSlotAt(int,int) const;
    int laneSlotAt(juce::Point<float>,int) const;
    juce::Slider laneSwing,lanePitch,laneGain,lanePan;
    juce::ComboBox lanePalette,laneRhythm;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> laneSwingAttach;
    static constexpr int breakSelection=-2;
    int selectedLane=-1, laneDragSlot=-1;
    std::pair<int,int> inspectedLaneMaterial{-1,0};
    int laneMaterial=1;
    float laneDragY=0.f, laneDragDb=0.f;
    void setLaneMaterial(int material);
    void refreshLaneInspector(const LaneSettings&);

    bool laneOn=false;
    void modeChanged(bool);
    void drawLane(juce::Graphics&,const Params&);
    void drawTable(juce::Graphics&,bool relay=false);
};
}
