// Include after ProcessorSmoke's check(), ready() and saveLaneTake().
static void verifyRound2Export() {
    constexpr double rate=48000.;
    rb::Processor p;
    p.prepareToPlay(rate,256);
    check(p.loadInitLane(),"Could not initialise Break-only export fixture");
    p.set("steplane",1);
    p.set("sync",0);
    p.set("bpm",128);
    p.setLaneStepCount(16);
    p.setLaneDivision(1); // 1/16
    p.set("lanehandoff",4);
    p.set("lanebreakend",4);
    check(p.fire(false,44),"Bounded Break-only take did not launch");
    ready(p);
    const auto bounded=p.latest();
    constexpr size_t grid=90000;
    check(bounded && bounded->take.scene.hits.empty() && bounded->take.drumHits==0 &&
          bounded->take.breakAt>0. && bounded->take.audibleHits>0 &&
          bounded->take.left.size()<grid && bounded->loopSamples==grid,
          "Expected a short Break-only render with a full-grid preview loop");
    const auto capture=saveLaneTake(p);
    const auto origin=size_t(std::llround(capture.trimSeconds*rate));
    const auto length=bounded->take.left.size();
    check(p.latest()==bounded,"Keep Grid export must not replace or lengthen the playback render");
    check(capture.sourceClip==bounded->id && capture.seconds==double(grid)/rate &&
          capture.gridPadSeconds==double(grid-length)/rate && origin>0 && capture.file!=capture.trimmedFile,
          "Break-only timeline capture metadata is incorrect");

    AudioFormatManager af;
    af.registerBasicFormats();
    std::unique_ptr<AudioFormatReader> keep(af.createReaderFor(capture.file)),trim(af.createReaderFor(capture.trimmedFile));
    check(keep && trim && keep->lengthInSamples==int64(grid) && trim->lengthInSamples==int64(length-origin),
          "Only the Keep Grid WAV should be padded to 16 steps");
    AudioBuffer<float> padded(2,int(grid)),cropped(2,int(length-origin));
    check(keep->read(&padded,0,padded.getNumSamples(),0,true,true) &&
          trim->read(&cropped,0,cropped.getNumSamples(),0,true,true),"Could not decode both Break WAVs");
    for(size_t i=0;i<grid;++i) for(int ch=0;ch<2;++ch) {
        const auto sample=padded.getSample(ch,int(i));
        if(i>=length) {
            check(sample==0.f,"Padded Break tail must be digital silence");
        } else {
            const auto& expected=ch==0?bounded->take.left:bounded->take.right;
            check(std::abs(sample-expected[i])<2e-7f,"Keep Grid shifted or changed source audio");
            if(i>=origin) check(sample==cropped.getSample(ch,int(i-origin)),
                                "Trim must retain identical audio without added end padding");
        }
    }

    // A full physics Break outlasting its grid must not be clamped to one pattern.
    p.stop();
    p.setLaneDivision(7); // 1/128
    p.set("lanebreakend",0);
    p.set("lanehandoff",2);
    check(p.fire(false,44),"Unbounded Break-only take did not launch");
    ready(p);
    const auto full=p.latest();
    check(full!=nullptr,"Missing unbounded Break playback render");
    const auto shortGrid=size_t(std::llround(full->take.scene.stop*rate));
    check(full->take.breakScene && full->take.left.size()>shortGrid &&
        std::any_of(full->take.left.begin()+shortGrid,full->take.left.end(),
                    [](float value){return std::abs(value)>.001f;}),
        "Expected audible natural Break tail beyond the grid");
    const auto fullCapture=saveLaneTake(p);
    std::unique_ptr<AudioFormatReader> fullWave(af.createReaderFor(fullCapture.file));
    check(fullWave && fullWave->lengthInSamples==int64(full->take.left.size()) && fullCapture.gridPadSeconds==0.,
          "Keep Grid export must retain audible natural tail beyond one grid");
    AudioBuffer<float> tail(2,int(fullWave->lengthInSamples-int64(shortGrid)));
    check(fullWave->read(&tail,0,tail.getNumSamples(),int64(shortGrid),true,true) &&
          tail.getMagnitude(0,0,tail.getNumSamples())>.001f,
          "Keep Grid WAV replaced an audible natural Break tail with silence");
}
