// Include after the processor smoke check() and ready() helpers.
static void verifyRound2Transport() {
    struct TransportHost final:juce::AudioPlayHead {
        double ppq=.98,bpm=120.;
        bool rolling=true,timingAvailable=true;
        juce::Optional<PositionInfo> getPosition() const override {
            PositionInfo p;
            p.setIsPlaying(rolling);
            if(timingAvailable) {p.setPpqPosition(ppq);p.setBpm(bpm);}
            return p;
        }
    } host;
    rb::Processor p;
    constexpr int blockSize=256;
    constexpr double sampleRate=48000.;
    constexpr double ppqPerBlock=blockSize/24000.;
    p.prepareToPlay(sampleRate,blockSize);p.setPlayHead(&host);
    check(p.loadInitLane(),"Could not initialize the transport fixture");
    p.set("steplane",1);p.set("sync",1);
    p.setLaneStepCount(16);p.setLaneDivision(1);
    p.set(rb::kLaneStepIds[0],2);p.set(rb::kLaneStepIds[1],3);
    p.set(rb::kLaneStepIds[7],4);p.set(rb::kLaneStepIds[10],1);
    juce::AudioBuffer<float> audio(2,blockSize);
    juce::MidiBuffer midi;
    const auto block=[&] {p.processBlock(audio,midi);};
    const auto silent=[&] {return audio.getMagnitude(0,blockSize)==0.f;};
    block(); // Learn the host tempo before queuing.
    check(p.fire(false,32),"Could not start the synced lane");ready(p);
    const auto shot=p.latest();
    check(shot && shot->loopSamples==96000,"Transport fixture must loop on a 4/4 bar");
    block();
    check(p.playedSamples.load()==-2 && silent(),"Synced lane did not wait for beat one");
    host.rolling=false;
    block();
    check(p.playedSamples.load()==-2 && silent(),"Stopping before the launch beat must not trigger an audition");
    host.rolling=true;host.ppq=.995;
    block();
    check(p.playedSamples.load()==136,"Host start was not at the exact launch sample");
    for(int i=0;i<120;++i) check(audio.getSample(0,i)==0.f,"Lane sounded before its queued beat");
    host.ppq+=ppqPerBlock;
    block();
    check(p.playedSamples.load()==392,"Contiguous host play lost or advanced the lane's phase");

    const auto verifySeek=[&](double ppq,int sourceFrame) {
        host.ppq=ppq;
        block();
        check(p.playedSamples.load()==sourceFrame+blockSize,"A DAW locate or loop wrap did not seek to the musical phase");
        const auto& source=shot->loopAudio[0].empty()?shot->take.left:shot->loopAudio[0];
        for(int i=0;i<blockSize;++i)
            check(audio.getSample(0,i)==source[size_t(sourceFrame+i)],"DAW seek still mixed audio from the old play position");
    };
    verifySeek(3.50,60000); // 2.5 beats since the actual launch.
    verifySeek(1.25,6000); // Host loop rewound to a previously played beat.

    host.rolling=false;
    block();
    check(p.playedSamples.load()==6256 && silent(),"Host stop must silence a started synced lane and keep its phase");
    host.timingAvailable=false;
    block();
    check(p.playedSamples.load()==6256 && silent(),"Host stop must also work when the stopped position omits PPQ and BPM");
    host.rolling=true;host.timingAvailable=true;
    verifySeek(2.75,42000); // Resume from a different timeline position.

    p.stop();
    block();
    check(p.playedSamples.load()==-1,"Plugin Stop did not cancel the synced lane");
    host.rolling=false;
    check(p.fire(false,32),"Explicit audition while stopped did not start");ready(p);
    block();
    check(p.playedSamples.load()==blockSize,"A new explicit audition must play immediately with the host stopped");
    block();
    check(p.playedSamples.load()==2*blockSize,"A stopped-host audition must free-run");

    p.stop();p.set("sync",0);host.rolling=true;
    check(p.fire(false,32),"Could not start the Sync-off lane");ready(p);
    block();
    check(p.playedSamples.load()==blockSize,"Sync off must bypass host quantization");
    host.ppq=8.;
    block();
    check(p.playedSamples.load()==2*blockSize,"Turning Sync off must ignore a DAW locate");
    host.rolling=false;
    block();
    check(p.playedSamples.load()==3*blockSize,"Turning Sync off must ignore DAW Stop");
}
