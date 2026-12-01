// Include after the smoke test's check() and ready() helpers.
static void verifyEmptySlotEngine() {
    constexpr auto rate=8000.;
    rb::Bank bank{},synth{};
    for(size_t m=0;m<bank.size();++m) for(size_t v=0;v<bank[m].size();++v) {
        const auto level=float(1+m*2+v)*.04f;
        bank[m][v]=std::make_shared<rb::Sample>(rb::Sample{rate,std::vector<float>(256,level),{}});
        synth[m][v]=std::make_shared<rb::Sample>(rb::Sample{rate,std::vector<float>(256,-level),{}});
    }
    const auto sounds=[](const rb::Take& take) {
        const auto hasSignal=[](const auto& channel) {
            return std::any_of(channel.begin(),channel.end(),[](float value){return std::abs(value)>1.e-5f;});
        };
        return hasSignal(take.left)||hasSignal(take.right);
    };
    rb::Params p;
    p.lane.enabled=true;
    p.lane.steps.fill(0);p.lane.steps[0]=1;
    const auto playLane=[&](const rb::Custom& imports=rb::Custom{}) {
        return rb::render(p,bank,imports,rate,nullptr,&synth);
    };
    const auto autoVoice=playLane();
    check(sounds(autoVoice),"Auto should still render a factory voice");
    p.materialSlots[0]=5;
    const auto fixedVoice=playLane();
    check(sounds(fixedVoice) && fixedVoice.left!=autoVoice.left,"An explicit factory slot should not be Auto");
    p.materialSlots[0]=rb::factorySampleCount;
    const auto silent=playLane();
    check(!sounds(silent) && silent.audibleHits==0 && silent.scene.hits.size()==1,
          "A Rack ball pointing at an empty user slot must keep its event without sounding");
    check(silent.left.capacity()==0 && silent.right.capacity()==0,
          "A silent lane should not reserve two full-length render buffers for its transport");
    rb::Custom imported{};
    imported[0]=bank[1][0];
    check(sounds(playLane(imported)),"An occupied user slot should still sound");
    p.lane.paletteOverrides[0]=1;
    const auto override=playLane();
    check(sounds(override) && override.left!=autoVoice.left && override.left==playLane(imported).left,
          "An explicit ball bank must bypass both empty and occupied Rack slots");

    p.lane.enabled=false;p.rack.mode=2;
    rb::Scene pair;
    pair.bodies.resize(2);
    pair.hits.push_back({.10,{.75,.5},0,.7,false,1,true,0,1});
    auto audibleOnly=[&](int material) {
        auto scene=pair;
        scene.hits[0].material=material;
        scene.hits[0].other=-1;
        scene.hits[0].pair=false;
        return scene;
    };
    // Lock each surviving voice to a factory slot since the two roles draw separate RNG streams.
    p.materialSlots[1]=0;
    const auto onlyPartner=audibleOnly(1);
    const auto wantedPartner=rb::render(p,bank,{},rate,&onlyPartner);
    const auto gotPartner=rb::render(p,bank,{},rate,&pair);
    check(sounds(gotPartner) && gotPartner.left==wantedPartner.left && gotPartner.right==wantedPartner.right &&
          gotPartner.audibleHits==1 && gotPartner.scene.hits[0].material==0 && gotPartner.scene.hits[0].other==1,
          "An empty primary collision slot must not suppress or color the audible partner");
    p.materialSlots[0]=0;p.materialSlots[1]=rb::factorySampleCount;
    const auto onlyPrimary=audibleOnly(0);
    const auto wantedPrimary=rb::render(p,bank,{},rate,&onlyPrimary);
    const auto gotPrimary=rb::render(p,bank,{},rate,&pair);
    check(sounds(gotPrimary) && gotPrimary.left==wantedPrimary.left && gotPrimary.right==wantedPrimary.right,
          "An empty collision partner must not suppress or color the audible primary");
    p.materialSlots[0]=rb::factorySampleCount;
    const auto emptyPair=rb::render(p,bank,{},rate,&pair);
    check(!sounds(emptyPair) && emptyPair.audibleHits==0 && emptyPair.scene.hits.size()==1,
          "Two empty collision slots must not produce a sound");
}

#ifndef RB_EMPTY_SLOT_ENGINE_ONLY
static void verifyEmptySlotProcessor() {
    rb::Processor p;
    p.prepareToPlay(8000.,256);
    p.set("sync",0);p.set("steplane",1);p.set("lanehandoff",0);p.set("drumsenabled",0);
    for(int i=0;i<16;++i) p.clearLaneSlot(i);
    p.set(rb::kLaneStepIds[0],1);
    p.selectMaterialSlot(0,rb::factorySampleCount);
    check(p.materialLabel(0)=="Empty slot","Regression requires an empty user slot");
    juce::AudioBuffer<float> block(2,256);
    juce::MidiBuffer midi;
    p.toggleMaterialPreview(0);
    const auto waitPreview=[&](bool expectAudio) {
        bool heard=false;
        for(int i=0;i<250;++i) {
            p.processBlock(block,midi);
            heard|=block.getMagnitude(0,block.getNumSamples())>1.e-5f;
            if((!expectAudio && p.previewingMaterial()==-1) || (expectAudio && heard)) break;
            juce::Thread::sleep(4);
        }
        return heard;
    };
    check(!waitPreview(false) && p.previewingMaterial()==-1,"An empty user slot must be silent in preview");
    check(p.fire(false,77),"Could not start the empty-slot Step Lane");
    ready(p);
    const auto silent=p.latest();
    check(silent && silent->loopSamples>0 && silent->take.left.empty() &&
          silent->take.audibleHits==0 && silent->take.scene.hits.size()==1,
          "The same empty user slot must keep transport running silently during Step Lane playback");
    p.processBlock(block,midi);
    check(p.playedSamples.load()>=0 && block.getMagnitude(0,block.getNumSamples())==0.f,
          "A running empty-slot lane must produce no signal at the audio output");
    check(p.saveLane(),"Could not request a Take from the silent lane");
    ready(p);
    check(p.takeCount()==0,"An all-empty-slot lane should not export a silent Take");
    p.stop();
    p.set(rb::kLanePaletteIds[0],2); // Explicit Synth; zero selects Rack.
    check(p.fire(false,77),"Could not start the explicit-bank Step Lane");
    ready(p);
    const auto backed=p.latest();
    check(backed && backed!=silent && backed->take.audibleHits==1 &&
          std::any_of(backed->take.wave.begin(),backed->take.wave.end(),[](float x){return x>1.e-5f;}),
          "An explicit ball bank must sound even with an empty selected Rack slot");
    p.stop();
    p.selectMaterialSlot(0,-1);
    p.toggleMaterialPreview(0);
    check(waitPreview(true),"Selecting Auto must bring back a factory preview");
}
#endif
