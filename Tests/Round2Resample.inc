    {
        const auto harmonic=[](const std::vector<float>& data,double hz,double rate,size_t start,size_t frames) {
            double x=0.,y=0.;
            for(size_t i=start;i<start+frames;++i) {
                const double phase=2.*rb::pi*hz*i/rate;
                x+=data[i]*std::cos(phase);y+=data[i]*std::sin(phase);
            }
            return 2.*std::hypot(x,y)/frames;
        };
        const auto voice=[](double rate,double leftHz,double rightHz) {
            auto sample=std::make_shared<rb::Sample>();
            sample->rate=rate;
            const auto n=size_t(rate*.24);
            sample->left.resize(n);sample->right.resize(n);
            for(size_t i=0;i<n;++i) {
                sample->left[i]=float(.1*std::sin(2.*rb::pi*leftHz*i/rate));
                sample->right[i]=float(.1*std::sin(2.*rb::pi*rightHz*i/rate));
            }
            return sample;
        };
        rb::Params p;
        p.lane.enabled=true;
        p.lane.length=1;
        p.lane.steps[0]=1;
        p.lane.semitones[0]=12;
        rb::Custom test;
        const auto imported=rb::renderDrumVoice(0,0,48000.,voice(96000.,30000.,1000.));
        check(imported.left.size()==11520 && harmonic(imported.right,1000.,48000.,960,3840)>.09 &&
              harmonic(imported.left,18000.,48000.,960,3840)<.00006,
              "Resampling an imported drum must preserve the pass band and reject folded high frequencies");
        p.materialSlots[0]=rb::materialSlotCount-1; // User File.
        test[0]=voice(48000.,15000.,3000.);
        const auto pitched=rb::render(p,bank,test,48000.);
        check(pitched.audibleHits==1 && pitched.left.size()>=4800,"Transposed collision lost its hit");
        check(harmonic(pitched.right,6000.,48000.,480,3840)>.03,
              "Pitch filtering dulled an in-band Step Lane voice");
        check(harmonic(pitched.left,18000.,48000.,480,3840)<.00006,
              "Step Lane folded a pitch-shifted ultrasonic tone into the output");

        p.lane.semitones[0]=0;
        const auto unity=rb::render(p,bank,test,48000.);
        check(harmonic(unity.left,15000.,48000.,960,3840)>.03,
              "Unity playback should retain its original bandwidth");
        p.lane.semitones[0]=-12;
        const auto down=rb::render(p,bank,test,48000.);
        check(harmonic(down.left,7500.,48000.,960,3840)>.03,
              "Down-pitch playback should retain its original bandwidth");

        p.lane.semitones[0]=24;
        test[0]=voice(192000.,28000.,1000.);
        const auto extreme=rb::render(p,bank,test,48000.);
        check(extreme.left.size()>=1920 && harmonic(extreme.right,4000.,48000.,240,1440)>.03,
              "High source rate pitch-up lost the low-frequency pass band");
        check(harmonic(extreme.left,16000.,48000.,240,1440)<.00006,
              "High source rate pitch-up did not filter aliasing at 16x source increment");

        rb::Params physics;
        physics.pitch=12.;physics.dark=0.;physics.volume=0.;
        physics.materialSlots[0]=physics.materialSlots[1]=rb::materialSlotCount-1;
        test[0]=voice(48000.,20000.,4000.);
        rb::Scene locked;
        locked.hits={{0.,{.8,.5},1,1.},{.1,{.8,.5},0,1.}};
        const auto collision=rb::renderSingle(physics,bank,test,48000.,&locked);
        const auto collisionRatio=std::exp2(1.-std::exp(-.48));
        check(collision.audibleHits==1 && collision.right.size()>=10000 &&
              harmonic(collision.right,4000.*collisionRatio,48000.,5760,3840)>.03 &&
              harmonic(collision.left,48000.-20000.*collisionRatio,48000.,5760,3840)<.00006,
              "Regular collision pitch fall wrapped an ultrasonic component into the audible band");

        test[0]=voice(192000.,28000.,1000.);
        const auto pair=rb::excitePair(*test[0],*test[0],48000.,0,0.,0,0);
        check(harmonic(pair.left,20000.,48000.,960,3840)<.00006 &&
              harmonic(pair.right,1000.,48000.,960,3840)>.1,
              "Pair input-rate conversion aliased before the cross-FX");
        rb::PitchedResampler direct;
        const std::vector<float> data{.25f,.5f,1.f};
        const auto mono=direct.read(data,{},1.5,direct.kernel(.75));
        check(mono.left==.75 && mono.right==.75 && direct.kernel(1.)==nullptr,
              "Legacy mono linear playback changed at unity or lower increment");

        // A at the oldest slot followed by B's cache miss used to risk
        // replacing A in-place before the pair read either source.
        direct.kernel(1.25);
        for(double increment:{1.5,1.75,2.,2.25,2.5,2.75,3.}) direct.kernel(increment);
        const auto* heldA=direct.kernel(1.25);
        const auto* heldB=direct.kernel(4.);
        std::vector<float> tone(1024);
        for(size_t i=0;i<tone.size();++i) tone[i]=float(std::sin(2.*rb::pi*.2*i));
        check(heldA!=heldB && direct.read(tone,{},256.5,heldA).left>.9 &&
              std::abs(direct.read(tone,{},256.5,heldB).left)<.001,
              "Two collision source-rate kernels must stay distinct on a full LRU cache");
    }
