static void verifyTakePreviewPreservesLane() {
    rb::Processor p;
    p.prepareToPlay(48000.,256);
    check(p.loadInitLane(),"Take preview fixture did not initialize");
    p.set("sync",0);p.setLaneStepCount(16);p.setLaneDivision(1);
    p.set(rb::kLaneStepIds[0],1);
    auto capture=saveLaneTake(p);
    p.set(rb::kLaneStepIds[0],2);
    check(p.fire(false),"Take preview fixture could not start the lane");ready(p);
    AudioBuffer<float> audio(2,256);MidiBuffer midi;
    p.processBlock(audio,midi);
    const auto clip=p.latest();
    check(clip && clip->take.lane.steps[0]==2 && p.playedSamples.load()==256,"Expected a different playing loop");
    check(p.toggleTakePreview(capture.id),"Could not request the Take preview");
    for(int i=0;i<500 && p.takePreviewPosition()<0;++i) Thread::sleep(2);
    check(p.takePreviewPosition()==0,"Take preview did not publish independently");
    WavAudioFormat format;
    std::unique_ptr<AudioFormatReader> reader(format.createReaderFor(capture.file.createInputStream().release(),true));
    AudioBuffer<float> expected(2,256);
    check(reader && reader->read(&expected,0,256,0,true,true) && expected.getMagnitude(0,256)>0.f,
          "Take preview fixture did not export audio");
    p.processBlock(audio,midi);
    check(p.takePreviewPosition()==256 && p.playedSamples.load()==512 && p.latest()==clip,
          "Preview must advance its own cursor while the lane keeps playing");
    for(int channel=0;channel<2;++channel)
        check(std::equal(expected.getReadPointer(channel),expected.getReadPointer(channel)+256,audio.getReadPointer(channel)),
              "Take audition should solo the captured file, not layer in the current pattern");
    for(int i=0;i<500 && p.previewingTake();++i) p.processBlock(audio,midi);
    check(!p.previewingTake() && p.playedSamples.load()>=0 && p.audibleClip.load()==clip->id && p.latest()==clip,
          "Natural preview end must reveal the same running lane, not stop it");
    for(int i=0;i<500;++i) {
        p.processBlock(audio,midi);
        if(audio.getMagnitude(0,256)>0.f) break;
    }
    check(audio.getMagnitude(0,256)>0.f,"The preserved running lane must be audible after preview");
    check(p.toggleTakePreview(capture.id) && p.toggleTakePreview(capture.id),
          "Take preview could not be toggled off");
    p.processBlock(audio,midi);
    check(!p.previewingTake() && p.playedSamples.load()>=0,"Canceling a preview must not stop the lane");
}

static void verifyBreakAuditionBoundaries() {
    rb::Processor p;
    p.prepareToPlay(48000.,256);
    check(p.loadInitLane(),"Could not initialise Break audition fixture");
    p.set("sync",0);
    for(const auto* step:rb::kLaneStepIds) p.set(step,1);
    const auto take=saveLaneTake(p);
    check(p.setBreakTake(take.id),"Could not use the captured pattern as a Break");
    p.set("lanehandoff",1);p.set("lanebreakend",1);p.set(rb::kBreakMute,1);
    check(p.fire(false),"Could not play the underlying Step Lane");ready(p);
    const auto clip=p.latest();
    MidiBuffer midi;
    AudioBuffer<float> firstBlock(2,256);
    p.processBlock(firstBlock,midi);
    const auto start=p.playedSamples.load();
    const auto beginPreview=[&] {
        p.toggleBreakPreview();
        // Saving queues behind preview preparation on the same worker without advancing playback.
        check(p.saveLane(),"Could not synchronise the audition worker");ready(p);
        check(p.previewingBreak(),"The Break preview did not start");
    };
    beginPreview();
    constexpr int previewFrames=6000;
    AudioBuffer<float> crossing(2,8192);
    p.processBlock(crossing,midi);
    check(!p.previewingBreak() && p.playedSamples.load()==start+crossing.getNumSamples(),
          "The background loop should advance across the end of a Break audition");
    for(int ch=0;ch<2;++ch) {
        const auto& channel=clip->loopAudio[ch].empty()?(ch==0?clip->take.left:clip->take.right):clip->loopAudio[ch];
        const auto* actual=crossing.getReadPointer(ch);
        check(std::equal(actual+previewFrames,actual+crossing.getNumSamples(),channel.data()+start+previewFrames),
              "The background loop must resume on the first sample after a Break audition, even mid-block");
    }
    p.stop();
    p.set("lanehandoff",2);p.set("lanebreakend",4);
    beginPreview();
    p.processBlock(firstBlock,midi);
    p.set("lanehandoff",6);p.set("lanebreakend",8);
    AudioBuffer<float> toEnd(2,3*previewFrames-firstBlock.getNumSamples());
    p.processBlock(toEnd,midi);
    check(!p.previewingBreak(),"Moving the entire Break must preserve its three-step audition length");

    p.set("lanehandoff",1);p.set("lanebreakend",2);
    beginPreview();
    p.processBlock(firstBlock,midi);
    p.set("bpm",240);
    AudioBuffer<float> retimed(2,previewFrames-firstBlock.getNumSamples()/2);
    p.processBlock(retimed,midi);
    check(!p.previewingBreak(),"A bounded Break audition must follow the current BPM");

    p.set("lanehandoff",16);p.set("lanebreakend",16);
    beginPreview();p.processBlock(firstBlock,midi);
    p.setLaneStepCount(8);p.processBlock(firstBlock,midi);
    check(!p.previewingBreak(),"Hiding the auditioned range must release the preview");

    p.set("lanehandoff",1);p.set("lanebreakend",2);
    beginPreview();
    check(!p.setBreakTake(1000000) && p.previewingBreak(),"A failed source change must preserve the existing audition");
    check(p.setBreakTake(0) && !p.previewingBreak(),"Selecting another Break source must stop the old source");
    p.processBlock(firstBlock,midi);
    check(firstBlock.getMagnitude(0,256)==0.f,"The previous Break source continued after being replaced");
    p.toggleDrumPreview(0);
    check(p.loadInitLane() && p.previewingDrum()<0,"Loading a new preset must invalidate pending rack auditions");
    MemoryBlock state;p.getStateInformation(state);
    p.toggleMaterialPreview(0);
    p.setStateInformation(state.getData(),int(state.getSize()));
    check(p.saveLane(),"Could not drain the old audition after a project restore");ready(p);
    p.processBlock(firstBlock,midi);
    check(p.previewingMaterial()<0 && firstBlock.getMagnitude(0,256)==0.f,
          "A queued audition must not publish into a restored project");
}
