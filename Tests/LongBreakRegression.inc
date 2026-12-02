// Include after ProcessorSmoke's check(), ready(), saveLaneTake() and Host.
static void verifyLongBreakRegression() {
    static constexpr double rate=8000.;
    Host host;host.bpm=30.;host.ppq=0.;
    rb::Processor p;
    p.setPlayHead(&host);p.prepareToPlay(rate,256);
    check(p.loadInitLane(),"Long Break could not initialise a lane");
    p.set("sync",1);p.setLaneStepCount(16);
    const auto division=std::find_if(rb::laneDivisions.begin(),rb::laneDivisions.end(),[](const auto& d) {
        return d.note==1 && d.feel==rb::DivisionFeel::dotted;
    });
    check(division!=rb::laneDivisions.end(),"Dotted-whole division not available");
    p.setLaneDivision(int(division-rb::laneDivisions.begin()));
    p.set(rb::kLaneStepIds[1],2);p.set(rb::kLaneStepIds[15],3);
    p.set(rb::kLanePanIds[1],-50);p.set(rb::kLanePanIds[15],50);
    AudioBuffer<float> output(2,256);MidiBuffer midi;
    p.processBlock(output,midi);
    const auto capture=saveLaneTake(p);
    check(capture.seconds>=192. && capture.trimSeconds>11.9,
          "Expected a full 16-step dotted-whole take with silent lead-in at 30 BPM");
    check(p.setBreakTake(capture.id),"Could not select the complete long Break Take");
    const auto source=p.breakTakeAudio();
    const auto trimmedFrames=size_t(std::llround((capture.seconds-capture.trimSeconds)*rate));
    check(source && source->rate==rate && source->left.size()==trimmedFrames &&
          source->right.size()==trimmedFrames && trimmedFrames>size_t(rate*16),
          "Break selection truncated the trimmed WAV");
    const auto lateHit=std::any_of(source->right.begin()+size_t(rate*16),source->right.end(),
                                   [](float sample){return std::abs(sample)>.01f;});
    check(lateHit && source->left!=source->right,
          "Break selection truncated the trimmed WAV or lost stereo audio after 16 seconds");
    p.set("lanehandoff",1);p.set("lanebreakend",16);
    check(p.fire(false),"The selected long Break Take could not play");ready(p);
    const auto played=p.latest();
    check(played && played->take.breakUntil==192. && played->take.right==source->right,
          "The full grid window must play the entire stereo Take without an artificial 16-second cutoff");

    const auto preset=p.serialiseLanePreset();
    MemoryBlock state;p.getStateInformation(state);
    const auto verifyRestored=[&](rb::Processor& restored) {
        auto audio=restored.breakTakeAudio();
        check(audio && audio->rate==source->rate && audio->left==source->left && audio->right==source->right &&
              restored.breakTakeSelection().second=="Take 01" && restored.history().empty(),
              "A restored long Break must keep every stereo sample without the temporary Take Tray");
    };
    rb::Processor restored;
    restored.setStateInformation(state.getData(),int(state.getSize()));verifyRestored(restored);
    check(restored.loadLanePreset(preset),"The embedded long Break preset could not be loaded");
    verifyRestored(restored);

    // A legacy embed uses this same header followed by channel-planar float samples.
    auto xml=parseXML(preset);
    check(xml!=nullptr,"Long Break preset could not be parsed");
    auto* take=xml->getChildByName("BREAK_TAKE");
    check(take!=nullptr,"Long Break must be embedded in the lane preset");
    const auto legacyData=[](int frames,int written) {
        MemoryOutputStream raw;
        raw.writeDouble(rate);raw.writeInt(frames);raw.writeInt(1);
        for(int i=0;i<written;++i) raw.writeFloat(.25f);
        MemoryOutputStream packed;
        {GZIPCompressorOutputStream compressor(packed,1);
         check(compressor.write(raw.getData(),raw.getDataSize()),"Could not write legacy Break fixture");}
        return Base64::toBase64(packed.getData(),packed.getDataSize());
    };
    take->setAttribute("data",legacyData(2,2));
    check(restored.loadLanePreset(xml->toString()) && restored.breakTakeAudio()->left==std::vector<float>(2,.25f),
          "Legacy Break payloads must keep loading");
    for(const auto [declared,actual]:{std::pair<int,int>{int(300*rate),2}, {10000,2}, {2,3}}) {
        take->setAttribute("data",legacyData(declared,actual));
        const auto before=restored.breakTakeAudio();
        check(!restored.loadLanePreset(xml->toString()) && restored.breakTakeAudio()==before,
              "Oversized, truncated and overlong Break payloads must be rejected without changing the selected audio");
    }

    // Simulate a session WAV beyond the supported bound without mocking the importer.
    const auto path=capture.exportFile(true);
    check(path.deleteFile(),"Could not replace the temporary Break fixture");
    auto fileStream=path.createOutputStream();
    check(fileStream!=nullptr,"Could not create the oversized temporary Break fixture");
    WavAudioFormat wav;
    std::unique_ptr<AudioFormatWriter> writer(wav.createWriterFor(fileStream.get(),rate,2,24,{},0));
    check(writer!=nullptr,"Could not initialise the oversized WAV fixture");
    fileStream.release();
    AudioBuffer<float> silence(2,int(rate));silence.clear();
    for(int second=0;second<300;++second)
        check(writer->writeFromAudioSampleBuffer(silence,0,silence.getNumSamples()),"Could not extend the oversized Break fixture");
    writer.reset();
    check(!p.setBreakTake(capture.id) && p.breakTakeAudio()==source && p.errorText().contains("source limit"),
          "An oversized Take must report its limit, not replace the selected Break with a truncated source");
}
