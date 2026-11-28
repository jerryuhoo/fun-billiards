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
