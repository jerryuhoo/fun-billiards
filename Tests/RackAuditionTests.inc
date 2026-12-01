static void verifyRackAuditions() {
    constexpr int frames=9600;
    TemporaryFile wavFile(".wav");
    {
        WavAudioFormat wav;
        std::unique_ptr<OutputStream> stream=wavFile.getFile().createOutputStream();
        const auto options=AudioFormatWriterOptions{}.withSampleRate(96000.).withNumChannels(2).withBitsPerSample(24);
        auto writer=wav.createWriterFor(stream,options);
        check(writer!=nullptr,"Could not create the rack audition fixture");
        AudioBuffer<float> fixture(2,frames);
        for(int i=0;i<frames;++i) {
            fixture.setSample(0,i,float(.25*std::sin(2.*rb::pi*30000.*i/96000.)));
            fixture.setSample(1,i,float(.25*std::sin(2.*rb::pi*1000.*i/96000.)));
        }
        check(writer->writeFromAudioSampleBuffer(fixture,0,frames),"Could not write the rack audition fixture");
    }
    rb::Processor p;
    p.prepareToPlay(48000.,512);
    check(p.loadInitLane(),"Could not initialise rack auditions");
    p.loadMaterialSample(0,rb::factorySampleCount,wavFile.getFile());
    p.loadDrumSample(0,wavFile.getFile());
    AudioBuffer<float> block(2,2048);MidiBuffer midi;
    const auto listen=[&] {
        check(p.saveLane(),"Could not drain the sample preparation worker");ready(p);
        p.processBlock(block,midi);
    };
    for(bool drum:{false,true}) {
        if(drum) p.toggleDrumPreview(0);else p.toggleMaterialPreview(0);
        listen();
        check(block.getMagnitude(0,256,1024)<.0002f && block.getMagnitude(1,256,1024)>.24f,
              "96 kHz rack previews at 48 kHz should reject aliasing and preserve the audible channel");
        if(drum) p.loadDrumSample(0,{});else p.selectMaterialSlot(0,0);
        listen();
        check((drum?p.previewingDrum():p.previewingMaterial())==0 && block.getMagnitude(0,0,512)>.01f,
              "A new sound on the actively auditioned row should play immediately");
    }
    p.stop();
    p.selectMaterialSlot(0,1);p.loadDrumSample(0,wavFile.getFile());
    p.processBlock(block,midi);
    check(p.previewingMaterial()<0 && p.previewingDrum()<0 && block.getMagnitude(0,2048)==0.f,
          "Editing an idle rack should not start an audition");
    p.selectMaterialSlot(0,0);p.toggleMaterialPreview(0);listen();
    p.selectMaterialSlot(0,rb::materialSlotCount-1);listen();
    check(p.previewingMaterial()<0 && block.getMagnitude(0,2048)==0.f,
          "Browsing to an empty slot during an audition should fall silent");
}
