// Included by ProcessorSmoke.cpp after ready(), check(), and Host.
void verifyRound2Lifecycle() {
    AudioBuffer<float> audio(2,256);
    MidiBuffer midi;
    const auto assertSilent=[&](rb::Processor& processor,const char* error) {
        processor.processBlock(audio,midi);
        check(audio.getMagnitude(0,0,audio.getNumSamples())==0.f &&
              audio.getMagnitude(1,0,audio.getNumSamples())==0.f &&
              processor.playedSamples.load()==-1 && processor.audibleClip.load()==0,error);
    };
    {
        rb::Processor p;
        p.prepareToPlay(192000.,256);
        p.set("steplane",0);p.set("breaktable",0);p.set("sync",0);
        check(p.fire(false,85635),"Lifecycle test could not request automatic capture");
        p.releaseResources();
        p.prepareToPlay(48000.,256);
        ready(p);
        const auto takes=p.history();
        check(takes.size()==1 && takes.front().file.existsAsFile(),
              "Release/prepare canceled the capture rather than playback only");
        assertSilent(p,"An old automatic shot became playable after release/prepare");

        check(p.toggleTakePreview(takes.front().id),"Lifecycle test could not start Take preview");
        p.releaseResources();
        p.toggleMaterialPreview(0);
        p.prepareToPlay(48000.,256);
        // A render-only worker request queues behind both audition decodes; it does not play.
        p.set("steplane",1);
        check(p.saveLane(),"Lifecycle audition test could not drain render queue");ready(p);
        check(p.takeCount()==2 && p.previewingTake()==0 && p.previewingMaterial()==-1,
              "Release/prepare kept an old Take or sample preview");
        assertSilent(p,"An old Take or sample preview became playable after release/prepare");
    }
    {
        rb::Processor p;Host host;p.setPlayHead(&host);p.prepareToPlay(48000.,256);
        p.set("steplane",1);p.set("sync",1);
        p.processBlock(audio,midi);
        check(p.fire(false),"Lifecycle test could not queue Lane");ready(p);
        p.processBlock(audio,midi);
        check(p.playedSamples.load()==-2,"Lifecycle test expected a quantized Lane still waiting for launch");
        p.releaseResources();
        host.ppq=1.0;
        assertSilent(p,"Lane waiting on a host beat survived releaseResources");

        p.prepareToPlay(44100.,256);p.set("sync",0);
        check(p.fire(false),"Lifecycle prevented a new Lane start after prepare");ready(p);
        p.processBlock(audio,midi);
        const auto resumed=p.playbackSnapshot();
        check(resumed && resumed->clip && resumed->clip->take.rate==44100. &&
              resumed->cursor>=0 && p.audibleClip.load()==resumed->clip->id,
              "A deliberate new Lane start after prepare did not use the new sample rate");
    }
}
