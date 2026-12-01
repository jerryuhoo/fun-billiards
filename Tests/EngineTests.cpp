#include "../Source/Engine.h"
#include "../Source/LanePresets.h"
#include <cstdlib>
#include <iostream>
#include <numeric>

void check(bool b, const char* msg) { if(!b) {std::cerr<<msg<<"\n"; std::exit(1);} }
int main() {
    auto bank=rb::makeBank(); rb::Custom custom{};
    for(auto& group:bank) for(auto& item:group) check(item && item->left.size()>1000,"Empty factory sample");
    rb::Params p;
    auto a=rb::render(p,bank,custom,48000);
    check(a.scene.hits.size()>=3,"Too few default impacts");
    check(a.left.size()==a.right.size() && !a.left.empty(),"No stereo output");
    check(a.left==rb::render(p,bank,custom,48000).left,"Render was nondeterministic");
    auto fast=p;fast.bpm=240;
    auto b=rb::trace(fast);
    check(std::abs(a.scene.hits[0].t-2*b.hits[0].t)<1.e-6,"BPM failed to scale time");
    auto free=fast;free.sync=false;
    check(std::abs(rb::trace(free).hits[0].t-a.scene.hits[0].t)<1.e-6,"Free is not tempo-independent");
    auto drag=p;drag.elasticity=.45;
    check(rb::trace(drag).hits.size()<a.scene.hits.size(),"Low restitution failed to reduce bounces");
    auto targets=p;targets.sync=false;targets.angle=0.;
    const auto originalTargetShot=rb::trace(targets);
    auto& wood=targets.targets[1];
    wood.p={.53,rb::start.y};
    const auto solid=rb::trace(targets);
    check(solid.hits.size()>1 && solid.hits[0].material==wood.material &&
          solid.hits[0].t<originalTargetShot.hits[0].t && solid.hits[1].p.x<solid.hits[0].p.x,
          "Moved solid target did not trigger at its new position and reflect");
    wood.passThrough=true;
    const auto through=rb::trace(targets);
    const double launchSpeed=(.9+targets.power*4.75)*targets.speed;
    check(through.hits.size()>1 && through.hits[0].material==wood.material &&
          through.hits[0].t==solid.hits[0].t && through.hits[1].p.x>wood.p.x+wood.r &&
          std::abs((through.hits[1].p.x-through.hits[0].p.x)/(through.hits[1].t-through.hits[0].t)-launchSpeed)<1.e-8,
          "Pass-through target retriggered, deflected or slowed the cue ball on entry");
    auto resized=targets;
    resized.targets[1].r*=1.5;
    const auto wider=rb::trace(resized);
    check(!wider.hits.empty() && wider.hits[0].material==wood.material &&
          std::abs((through.hits[0].t-wider.hits[0].t)*launchSpeed-(resized.targets[1].r-wood.r))<1.e-8,
          "Resizing a fixed target should change where its collision fires");
    for(int angle=-180;angle<180;++angle) {
        auto q=p; q.angle=angle;q.elasticity=.93;q.power=.9;
        auto s=rb::trace(q);
        double last=0;
        for(const auto& h:s.hits) {
            check(h.t>last && std::isfinite(h.t),"Invalid or unordered time");
            check(h.p.x>=rb::radius-1e-4&&h.p.y>=rb::radius-1e-4&&h.p.x<=rb::width-rb::radius+1e-4&&h.p.y<=rb::height-rb::radius+1e-4,"Collision outside table");
            last=h.t;
        }
    }
    auto wave=std::make_shared<rb::Sample>();wave->left.assign(2048,.8f);wave->right.assign(2048,-.4f);
    custom.fill(wave);auto c=rb::render(p,bank,custom,44100);
    check(c.left!=c.right && *std::min_element(c.right.begin(),c.right.end())<-.1,"Custom stereo did not render");
    auto dry=p;dry.pitch=0;dry.dark=0;dry.volume=0;
    auto flat=rb::render(dry,bank,{},48000);
    check(flat.left!=a.left,"Decay did not change sound");
    auto shuf=p;shuf.shuffle=true;
    check(rb::render(shuf,bank,{},48000).left!=a.left,"Shuffle did not change sound");
    for(auto x:a.left) check(std::isfinite(x)&&std::abs(x)<=1.f,"Unbounded sample");
    auto q=p;
    for(int i=0;i<4;++i) {
        q=p;
        q.glitch.chance=1.;
        q.glitch.mix=.9;
        *(std::array<bool*,4>{&q.glitch.stutter,&q.glitch.reverse,&q.glitch.crush,&q.glitch.ring}[size_t(i)])=true;
        auto fx=rb::render(q,bank,custom,48000), original=rb::render(p,bank,custom,48000);
        check(fx.left!=original.left,"Glitch did not change signal");
        check(fx.left==rb::render(q,bank,custom,48000).left,"Glitch is not deterministic");
        for (auto x:fx.left) check(std::isfinite(x)&&std::abs(x)<=1.f,"Unbounded glitch sample");
        check(fx.scene.hits.size()==original.scene.hits.size(),"Glitch changed physics");
        q.glitch.bypassed=true;
        const auto bypassed=rb::render(q,bank,custom,48000);
        check(bypassed.left==original.left && bypassed.right==original.right,
              "Bypassed Free Table Glitch should render the dry shot");
        q.glitch.bypassed=false;
        q.glitch.chance=0;
        check(rb::render(q,bank,custom,48000).left==original.left,"Chance zero altered the dry baseline");
        q.glitch.chance=1;q.glitch.mix=0;
        check(rb::render(q,bank,custom,48000).left==original.left,"Mix zero altered the dry baseline");
    }
    q=p;
    q.glitch.stutter=true; q.glitch.chance=1; q.glitch.mix=1;
    auto isolated=std::make_shared<rb::Sample>();
    isolated->left.assign(1500,.6f);custom.fill(isolated);
    auto ratchet=rb::render(q,bank,custom,48000);
    auto t0=size_t(std::llround(ratchet.scene.hits.front().t*48000));
    auto step=size_t(std::llround(q.glitch.stepSeconds()*48000));
    check(step==3000,"1/32 at 120 BPM must be 3000 samples at 48 kHz");
    check(std::abs(ratchet.left[t0+step+100])>.01f && ratchet.left[t0+step-100]==0.f,"Stutter pulse outside expected step");
    auto longRatchet=q;longRatchet.glitch.step=0;longRatchet.glitch.bpm=40;longRatchet.glitch.repeats=8;
    check(rb::render(longRatchet,bank,custom,48000).left.size()>ratchet.left.size(),"Extra glitch tail was truncated");
    rb::Params billiards;
    billiards.rack.enabled=true;billiards.rack.balls=21;
    billiards.power=1;billiards.speed=1.55;billiards.angle=0;
    auto spread=rb::traceBreak(billiards);
    check(spread.bodies.size()==22,"Incorrect rack ball count");
    check(rb::setupBreak(0).size()==4 && rb::setupBreak(2).size()==4 &&
          rb::setupBreak(rb::rackBallLimit+1).size()==size_t(rb::rackBallLimit+1),
          "Rack creation must clamp once to the supported range, including the cue ball");
    auto paired=std::count_if(spread.hits.begin(),spread.hits.end(),[](const rb::Hit& h){return h.pair;});
    check(paired>=20 && spread.hits.size()-size_t(paired)>=10,"A power break must generate pair and wall hits");
    check(std::count_if(spread.bodies.begin()+1,spread.bodies.end(),[&](const rb::Body& b){
        return (rb::ballAt(spread,size_t(&b-spread.bodies.data()),1.)-b.p).len()>.08;})>=10,
          "The rack did not physically move");
    for(auto& frame:spread.frames) for(size_t j=0;j<spread.bodies.size();++j) {
        auto b=frame.positions[j];auto r=spread.bodies[j].radius;
        check(b.x>=r-1.e-8 && b.x<=rb::width-r+1.e-8 && b.y>=r-1.e-8 && b.y<=rb::height-r+1.e-8,"Ball left table");
        for(size_t k=0;k<j;++k)
            check((b-frame.positions[k]).len()>=r+spread.bodies[k].radius-.0015,"Body overlap after collision");
    }
    double last=0;
    for(auto& h:spread.hits) {
        check(h.t>=last && h.other>=0 && h.other<rb::types,"Out-of-order or incomplete contact");
        last=h.t;
    }
    auto add=rb::render(billiards,bank,{},48000);
    auto normalPockets=billiards;
    normalPockets.sync=false;normalPockets.rack.railPockets=true;normalPockets.rack.balls=15;
    normalPockets.angle=-1;normalPockets.power=.94;normalPockets.speed=1.18;normalPockets.elasticity=.75;
    const auto quietPots=rb::render(normalPockets,bank,{},48000);
    check(quietPots.scene.lastRailPocketTime()>0. && quietPots.scene.pocketAt[0]<0 &&
          !quietPots.scene.hasPocket && std::none_of(quietPots.scene.hits.begin(),quietPots.scene.hits.end(),
              [](const rb::Hit& hit){return hit.capture;}),
          "Regular pockets should pot object balls without triggering Capture Pocket");
    normalPockets.rack.pocketSound=true;
    const auto heardPots=rb::render(normalPockets,bank,{},48000);
    const auto pots=std::count_if(heardPots.scene.pocketAt.begin(),heardPots.scene.pocketAt.end(),[](int slot){return slot>=0;});
    check(heardPots.scene.pocketAt==quietPots.scene.pocketAt && heardPots.scene.gone==quietPots.scene.gone &&
          heardPots.audibleHits==quietPots.audibleHits+size_t(pots) && heardPots.left!=quietPots.left,
          "Pocket Sound should add only audible feedback to the same physics");
    std::vector<float> prev=add.left;
    for(int i=1;i<=3;++i) {
        billiards.rack.mode=i;
        auto coupled=rb::render(billiards,bank,{},48000);
        check(coupled.left!=add.left && coupled.left!=prev && coupled.scene.hits.size()==add.scene.hits.size(),"Cross mode not distinct");
        check(coupled.scene.hits.front().t==add.scene.hits.front().t,"Cross mode changed physics");
        for(auto x:coupled.right) check(std::isfinite(x)&&std::abs(x)<=1.f,"Unbounded cross-mode sample");
        prev=std::move(coupled.left);
    }
    billiards.rack.depth=0;
    check(add.left==rb::render(billiards,bank,{},48000).left,"Cross Depth zero not exact Mix");
    auto toys=billiards;
    toys.rack.mode=0;toys.fill.prism=true;toys.fill.pocket=true;
    auto devices=rb::traceBreak(toys);
    int pockets=0,prisms=0;
    for(auto& h:devices.hits) {pockets+=h.capture;prisms+=h.prism;
        if(h.capture) check(devices.gone[size_t(h.a)]==h.t,"Capture did not remove a ball");
        if(h.prism) check(h.material==0||h.other==0,"Prism did not move material to glass");
    }
    check(pockets>0 && prisms>0,"Power shot did not exercise both toys");
    auto originalSettings=toys;originalSettings.fill.enabled=false;
    auto raw=rb::render(originalSettings,bank,{},48000,&devices);
    toys.fill.enabled=true;toys.fill.accent=true;toys.fill.glass=true;
    auto fill=rb::render(toys,bank,{},48000,&devices);
    check(fill.anchor==.5 && fill.audibleHits<=7 && fill.audibleHits>=3,"Fill arrangement failed");
    check(fill.scene.frames.size()==raw.scene.frames.size(),"Fill destructively modified stored trajectory");
    double landing=0;
    auto arranged=rb::arrange(devices,toys,landing);
    check(arranged.back().anchor && arranged.back().t==.5,"Anchor does not sit exactly on 1 beat");
    for(size_t i=1;i<arranged.size();++i) check(arranged[i].t>arranged[i-1].t,"Fill events not strictly ordered");
    toys.seed+=700;toys.angle=108;
    auto reroll=rb::render(toys,bank,{},48000,&fill.scene);
    check(fill.scene.hits[0].p.x==reroll.scene.hits[0].p.x && reroll.left!=fill.left,"Reroll didn't keep geometry and change tone");
    check(std::abs(rb::fillStart(2.8,0,4,1)-3.)<1.e-10,"4/4 fill scheduling");
    check(std::abs(rb::fillStart(2.8,0,3,.5)-5.5)<1.e-10,"Late 3/4 fill should wait for next available bar");
    auto frozen=rb::freezeImpact(*bank[1][0],48000);
    check(frozen.left.size()==30720 && frozen.left!=frozen.right,"Missing stereo grain freeze");
    rb::Params performer;
    performer.rack.enabled=true;performer.rack.balls=21;
    performer.power=1;performer.speed=1.55;performer.angle=0;
    performer.play.call=true;performer.fill.enabled=true;
    std::array<rb::Take,3> endings;
    for(int shape=0;shape<3;++shape) {
        performer.play.target=shape;
        performer.play.pockets[size_t(shape)]=rb::pocketCenter;
        auto st=rb::traceBreak(performer);
        check(st.sunk && st.called==shape,"Called pocket did not sink");
        check(std::count_if(st.hits.begin(),st.hits.end(),[](const rb::Hit& h){return h.payoff>=0;})==1,"More than one payoff");
        double mark=0.;
        auto e=rb::arrange(st,performer,mark);
        check(e.back().payoff==shape&&e.back().t==.5,"Called pocket failed to become downbeat payoff");
        endings[size_t(shape)]=rb::render(performer,bank,{},48000,&st);
    }
    check(endings[1].left.size()>endings[0].left.size() && endings[2].left.size()==24000,
          "Call endings have wrong release behavior");
    check(endings[0].left!=endings[1].left&&endings[0].left!=endings[2].left,"Call endings identical");
    auto failed=performer;failed.play.target=0;failed.play.pockets[0]={.25,.82};
    failed.angle=-90;failed.power=.04;failed.speed=.45;failed.rack.friction=2.5;
    auto miss=rb::render(failed,bank,{},48000);
    check(!miss.scene.sunk&&miss.scene.hits.empty()&&!miss.left.empty(),"Miss must still export");
    failed.fill.enabled=false;
    failed.glitch.stutter=true;
    failed.glitch.chance=1.;
    auto quietCall=rb::render(failed,bank,{},48000);
    check(quietCall.scene.hits.empty() && quietCall.audibleHits==1 && !quietCall.left.empty(),
          "A called shot without contact must render its fallback sound with Fill disabled");
    std::vector<rb::Hit> line{{.053,{},0,.03},{.101,{},0,.68},{.184,{},0,.58},{.302,{},0,.53},
        {.451,{},0,.04},{.50,{},0,.91}};
    line.back().anchor=true;auto untouched=line;
    performer.play.groove=3;performer.play.strength=1;rb::applyGroove(line,.5,performer.play);
    check(line[1].t!=untouched[1].t&&line[0].t==untouched[0].t&&line[4].t==untouched[4].t&&line.back().t==.5,
          "Groove must affect strong hits only, not downbeat");
    auto keyed=performer.play;keyed.key=true;keyed.root=2;keyed.scale=0;
    check(std::abs(rb::tunedHz(300,keyed)-293.6647679)<.001,"D/A tuning not exact");
    auto tA=rb::excitePair(*bank[0][0],*bank[1][0],48000,3,.84,0,1);
    auto tB=rb::excitePair(*bank[0][0],*bank[1][0],48000,3,.84,0,1,keyed);
    auto dA=rb::excitePair(*bank[0][0],*bank[1][0],48000,0,.84,0,1);
    auto dB=rb::excitePair(*bank[0][0],*bank[1][0],48000,0,.84,0,1,keyed);
    check(tA.left!=tB.left&&dA.left==dB.left,"Key changed dry material impact or did not change FM");
    rb::Params rails;rails.rack.enabled=true;rails.rack.balls=3;
    rails.power=1;rails.speed=1.55;rails.play.call=true;rails.play.target=1;
    for(auto slot:rb::pocketSlots) {
        rails.play.pockets[1]=slot;
        auto ray=slot-rb::breakStart;rails.angle=std::atan2(ray.y,ray.x)*180/rb::pi;
        auto landed=rb::traceBreak(rails);
        check(landed.sunk&&landed.called==1,"Aiming at a rail pocket failed to capture");
        check(std::count_if(landed.hits.begin(),landed.hits.end(),[](const rb::Hit& h){return h.payoff==1;})==1,
              "Rail socket activated the wrong payoff");
    }
    const auto syn=rb::makeAlternateBank(false), txt=rb::makeAlternateBank(true);
    for(auto* set:{&syn,&txt}) for(auto& m:*set) for(auto& v:m) {
        check(v && !v->left.empty() && v->left.size()==v->right.size(),"Missing expansion stereo voice");
        check(std::all_of(v->left.begin(),v->left.end(),[](float x){return std::isfinite(x)&&std::abs(x)<.751f;}),
          "Expansion voice exceeded its normalized range");
    }
    auto paletteShot=p;paletteShot.glitch={};paletteShot.angle=-21;
    const auto dryPalette=rb::render(paletteShot,bank,{},48000);
    std::vector<float> prior=dryPalette.left;
    for(int pick=1;pick<=3;++pick) {
        paletteShot.palette=pick;
        const auto rendered=rb::render(paletteShot,bank,{},48000,&dryPalette.scene,&syn,&txt);
        check(rendered.left!=dryPalette.left && rendered.left!=prior,"Palette did not change sound");
        check(rendered.scene.hits.size()==dryPalette.scene.hits.size(),"Palette changed trajectories");
        prior=rendered.left;
    }
    paletteShot.paletteMix=0;
    check(rb::render(paletteShot,bank,{},48000,&dryPalette.scene,&syn,&txt).left==dryPalette.left,
          "Hybrid layer zero should exactly preserve Material");
    rb::Custom user;user.fill(bank[0][0]);
    paletteShot.palette=1; auto aCustom=rb::render(paletteShot,bank,user,48000,&dryPalette.scene,&syn,&txt);
    paletteShot.palette=2; auto bCustom=rb::render(paletteShot,bank,user,48000,&dryPalette.scene,&syn,&txt);
    check(aCustom.left==bCustom.left,"Custom samples overridden by palette");
    rb::Params stepBanks;
    stepBanks.lane.enabled=true;stepBanks.lane.steps.fill(0);
    stepBanks.lane.steps[0]=stepBanks.lane.steps[12]=1;
    const auto fromRack=rb::render(stepBanks,bank,user,48000,nullptr,&syn,&txt);
    stepBanks.lane.paletteOverrides[12]=2;
    const auto mixedBanks=rb::render(stepBanks,bank,user,48000,nullptr,&syn,&txt);
    constexpr size_t secondBall=72000;
    check(std::equal(fromRack.left.begin(),fromRack.left.begin()+secondBall,mixedBanks.left.begin()) &&
          !std::equal(fromRack.left.begin()+secondBall,fromRack.left.end(),
                      mixedBanks.left.begin()+secondBall,mixedBanks.left.end()),
          "A Texture override should change only the selected Glass ball and bypass its rack sample");
    stepBanks.lane.paletteOverrides[0]=3;
    stepBanks.paletteMix=0.;
    const auto hybridStep=rb::render(stepBanks,bank,user,48000,nullptr,&syn,&txt);
    stepBanks.palette=1;stepBanks.paletteMix=1.;
    check(hybridStep.left==rb::render(stepBanks,bank,user,48000,nullptr,&syn,&txt).left &&
          hybridStep.left!=mixedBanks.left,"Explicit banks should be independent of the rack palette and blend");
    auto layer=rb::hybridVoice(*bank[0][0],*syn[0][0],.9);
    check(std::equal(layer.left.begin(),layer.left.begin()+420,bank[0][0]->left.begin()),
        "Hybrid did not preserve the initial dry transient");
    rb::Scene one;one.hits.push_back({.3,{.4,.6},0,.75});one.stop=.3;
    rb::Params modes;modes.glitch.chance=1;modes.glitch.mix=.78;
    const auto noFX=rb::render(modes,bank,{},48000,&one);
    modes.glitch.reverse=true;
    const auto after=rb::render(modes,bank,{},48000,&one);
    modes.glitch.reverseLead=true;
    const auto pre=rb::render(modes,bank,{},48000,&one);
    const int onset=14400;
    check(std::equal(noFX.left.begin()+onset,noFX.left.end(),pre.left.begin()+onset),
        "Reverse lead should preserve the exact impact transient and dry tail");
    check(after.left!=noFX.left && std::all_of(after.left.begin(),after.left.begin()+onset,[](float x){return x==0.f;}),
        "Legacy reverse must stay after the hit");
    check(std::any_of(pre.left.begin(),pre.left.begin()+onset,[](float x){return std::abs(x)>1.e-5f;}),
        "Reverse lead should add energy before the impact");
    check(pre.visuals.size()==2 && (pre.visuals[0].shape&rb::HitInward) && pre.visuals[0].t<.3 &&
        std::abs(pre.visuals[0].t+pre.visuals[0].life-.3)<1e-8, "Inward effect must track audio onset");
    modes.glitch.stutter=true;modes.glitch.ring=true;modes.glitch.crush=true;modes.glitch.reverseLead=false;
    auto stacked=rb::render(modes,bank,{},48000,&one);
    for(auto mask:{rb::HitStutter,rb::HitCrush,rb::HitRing,rb::HitReverse})
        check((stacked.visuals[0].shape&mask)!=0,"Missing actual collision visual effect");
    one.hits[0].t=0.;
    modes.glitch.reverseLead=true;
    auto earliest=rb::render(modes,bank,{},48000,&one);
    check(!earliest.left.empty() && std::none_of(earliest.visuals.begin(),earliest.visuals.end(),[](auto& v){return v.t<0.;}),
        "Reverse lead before file start must be safely omitted");
    {
        rb::Params lane;
        lane.lane.enabled=true;lane.lane.steps.fill(0);lane.bpm=128;
        lane.lane.steps[2]=2;lane.lane.steps[9]=rb::types+3;
        lane.fill.enabled=lane.fill.glass=lane.fill.accent=true;lane.rack.enabled=true;
        lane.play.call=true;lane.play.groove=3;lane.shuffle=true;lane.pitch=-24;lane.dark=1;
        auto shortVoice=std::make_shared<rb::Sample>();
        shortVoice->left.assign(256,.7f);
        rb::Custom hitSource;hitSource.fill(shortVoice);
        auto seq=rb::render(lane,bank,hitSource,48000);
        check(seq.scene.bodies.empty() && seq.anchor==0 && seq.audibleHits==2,
            "Lane must bypass physics, Fill to Beat and groove");
        check(seq.scene.hits[0].t==.234375 && seq.scene.hits[1].t==1.0546875 &&
              seq.scene.hits[1].material==2 && seq.scene.hits[1].impact==1.,
            "Lane rests, materials, BPM spacing or accents wrong");
        check(seq.left.size()==90000 && std::all_of(seq.left.begin(),seq.left.begin()+11250,[](float x){return x==0.f;}),
            "WAV must preserve the full grid and leading rests");
        check(seq.left[11250+32]>0.01f && seq.left[50625+32]>seq.left[11250+32],
            "Actual lane audio onset or accent incorrect");
        check(seq.left[16875+32]==0.f,"An empty step generated audio");
        lane.lane.length=8;lane.lane.division=0;
        lane.sync=false;lane.glitch.bpm=96;
        const auto half=rb::render(lane,bank,hitSource,48000);
        check(half.audibleHits==1 && half.scene.hits[0].t==.625 && half.left.size()==120000,
            "Eight-step limit, alternate division or manual BPM wrong");
        check(std::abs(rb::at(half.scene,.78125).x-(rb::laneSlot(2,8).x+rb::laneSlot(3,8).x)/2)<1.e-6,
            "Cue ball did not advance linearly between slots");
        lane.glitch.reverse=true;lane.glitch.reverseLead=true;lane.glitch.chance=1;
        const auto reverse=rb::render(lane,bank,hitSource,48000);
        check(reverse.scene.hits.front().t==half.scene.hits.front().t && (reverse.visuals[0].shape&rb::HitInward),
            "Reverse in lane should lead into the exact grid collision");
        lane.lane.steps.fill(0);
        check(rb::render(lane,bank,hitSource,48000).left.empty(),"Empty lane should not create a take");
        check(rb::laneLaunch(2.25)==3. && rb::laneLaunch(3.)==3. && rb::laneLaunch(-.6)==0.,
            "Lane launch is not aligned to the quarter note");
    }
    {
        for(int n:{8,16}) for(int div=0;div<3;++div) {
            rb::LaneSettings lane;lane.enabled=true;lane.length=n;lane.division=div;
            lane.steps[12]=rb::types+2;
            for(uint32_t seed=1;seed<72;++seed) for(int face=1;face<=6;++face) {
                const auto out=rb::rollLane(lane,seed,face);
                const auto again=rb::rollLane(lane,seed,face);
                check(out.steps==again.steps && out.tone==again.tone && out.tone>0 &&
                    out.tone<=65535 && out.tone!=lane.tone,"Dice seed not reproducible");
                check(out.length==n && out.division==div && out.enabled,"Roll changed grid settings");
                const auto end=out.steps.begin()+n;
                const auto hits=std::count_if(out.steps.begin(),end,[](int x){return x>0;});
                auto accents=std::count_if(out.steps.begin(),end,[](int x){return x>rb::types;});
                check(hits>=2 && hits<=6 && accents==1,"Roll produced invalid rhythm or accent");
                bool changed=false;
                for(int i=0;i<n;++i) changed|=(lane.steps[size_t(i)]>0)!=(out.steps[size_t(i)]>0);
                check(changed,"Reroll must change occupied steps, not just the material");
                for(int i=n;i<16;++i) check(out.steps[size_t(i)]==lane.steps[size_t(i)],"Roll erased hidden steps");
                lane=out;
            }
        }
        rb::Params v;v.lane.enabled=true;v.lane.steps.fill(0);v.lane.steps[3]=1;
        const auto old=rb::render(v,bank,{},48000);
        for(int tone=1;rb::laneVariant(v.lane.tone,0)==0;++tone) v.lane.tone=tone;
        const auto newVoice=rb::render(v,bank,{},48000);
        check(old.left!=newVoice.left && old.scene.hits.front().t==newVoice.scene.hits.front().t,
            "Dice tone must change sample without moving the step");
        rb::Custom overrides;overrides[0]=bank[0][2];
        const auto customA=rb::render(v,bank,overrides,48000);
        v.lane.tone=0;
        check(customA.left==rb::render(v,bank,overrides,48000).left,"Dice tone overrode a user sample");
    }
    {
        rb::Params b;b.lane.enabled=true;b.lane.length=8;b.lane.steps.fill(0);
        b.lane.steps[0]=b.lane.steps[1]=b.lane.steps[2]=b.lane.steps[3]=1;
        b.lane.semitones[1]=-1;b.lane.semitones[2]=12;b.lane.gainDb[3]=-6;
        b.lane.swing=60;
        auto tone=std::make_shared<rb::Sample>();
        tone->left.resize(3150);
        for(size_t i=0;i<tone->left.size();++i) tone->left[i]=float(.3*std::sin(2*rb::pi*480.*i/48000.));
        rb::Custom voices;voices[0]=tone;
        auto shaped=rb::render(b,bank,voices,48000);
        const auto& h=shaped.scene.hits;
        check(h.size()==4 && h[0].t==0. && std::abs(h[1].t-.150)<1e-8 &&
            h[2].t==.25 && std::abs(h[3].t-.40)<1e-8 && shaped.scene.stop==1.,
            "Swing must delay odd slots, preserving the starts of pairs and the end");
        check(h[1].transpose==-1 && h[2].transpose==12 &&
            std::abs(rb::at(shaped.scene,h[1].t).x-rb::laneSlot(1,8).x)<1e-8 &&
            std::abs(rb::at(shaped.scene,.075).x-(rb::laneSlot(0,8).x+rb::laneSlot(1,8).x)*.5)<1e-8,
            "Signed semitones or cue movement incorrect");
        auto frequency=[&](int start){
            // Measure sub-sample positive crossings of the synthesized collision.
            double first=-1,last=-1;int crossings=0;
            for(int i=start+120;i<start+1280;++i)
                if(shaped.left[size_t(i)]<=0 && shaped.left[size_t(i+1)]>0) {
                    const double x=i-shaped.left[size_t(i)]/(shaped.left[size_t(i+1)]-shaped.left[size_t(i)]);
                    if(first<0) first=x;
                    ++crossings;last=x;
                }
            return 48000.*double(crossings-1)/(last-first);
        };
        check(std::abs(frequency(0)-480)<.2 && std::abs(frequency(7200)-480*std::exp2(-1./12))<.6 &&
            std::abs(frequency(12000)-960)<.6,"Semitone controls did not transpose audio");
        const auto unlim=[&](size_t s){return std::atanh(double(shaped.left[s]));};
        check(std::abs(unlim(19200+325)/unlim(325)-std::pow(10.,-6./20.))<1e-5,
            "Per-ball dB gain not applied before master soft clip");
        check(shaped.left[7199]==0.f,"Swung trigger is not late enough in the audio");
        b.lane.swing=50;b.lane.gainDb[3]=0;b.lane.semitones.fill(0);
        const auto straight=rb::render(b,bank,voices,48000);
        check(straight.scene.hits[1].t==.125 && straight.scene.hits[3].t==.375,
            "50% should restore straight timing");
        b.lane.pan[0]=-100;b.lane.pan[1]=100;b.lane.pan[2]=24;
        const auto stereo=rb::render(b,bank,voices,48000);
        check(stereo.scene.hits[0].pan==-100 && stereo.scene.hits[1].pan==100 &&
              std::abs(stereo.left[325])>.01f && std::abs(stereo.right[325])<1.e-6f &&
              std::abs(stereo.right[6325])>.01f && std::abs(stereo.left[6325])<1.e-6f &&
              std::abs(stereo.right[12325])>std::abs(stereo.left[12325]),
              "Pan should control each ball's stereo position");
        b.lane.steps.fill(0);b.lane.steps[0]=1;b.lane.fxMask[0]=rb::LaneStutter;b.lane.fxMix[0]=100;
        const auto wetLeft=rb::render(b,bank,voices,48000);
        check(!wetLeft.left.empty() &&
              std::any_of(wetLeft.left.begin(),wetLeft.left.end(),[](float x){return std::abs(x)>.01f;}) &&
              std::all_of(wetLeft.right.begin(),wetLeft.right.end(),[](float x){return std::abs(x)<1.e-6f;}),
              "Stutter should respect a hard-panned ball");
    }
    {
        rb::Params p;p.lane.enabled=true;p.lane.steps.fill(0);
        p.lane.steps[1]=1;p.lane.steps[3]=2;p.lane.steps[12]=4;
        p.lane.swing=62;p.lane.handoff=4;p.bpm=128;p.seed=317;
        auto a=rb::render(p,bank,{},48000);
        check(a.breakScene && !a.breakScene->hits.empty() && a.breakScene->bodies.size()>1,"Relay missing physical rack");
        check(a.scene.hits.size()==1 && a.scene.hits[0].stepIndex==1 && a.audibleHits>1 &&
              std::abs(a.breakAt-.3796875)<1e-8,"Relay did not replace the selected swung slot");
        p.seed=124;
        const auto b=rb::render(p,bank,{},48000);
        const auto cut=size_t(std::llround(a.breakAt*a.rate));
        check(a.left.size()>cut && b.left.size()>cut && std::equal(a.left.begin(),a.left.begin()+cut,b.left.begin()) &&
              a.left!=b.left,"Relay must keep the programmed prefix and vary the physical tail");
        p.lane.handoff=1;
        const auto entirely=rb::render(p,bank,{},48000);
        check(entirely.breakAt==0 && entirely.scene.hits.empty() && entirely.left.size()>0,
            "Relay cannot launch at slot 1");
        p.lane.handoff=4;p.lane.breakEnd=8;
        const auto bounded=rb::render(p,bank,{},48000);
        check(!bounded.breakScene && bounded.breakAt==.3796875 && bounded.breakUntil==.9375 &&
              bounded.audibleHits>2 && bounded.scene.hits.size()==2 &&
              bounded.scene.hits[0].stepIndex==1 && bounded.scene.hits[1].stepIndex==12,
              "A bounded rack must replace only its swung interval and resume the remaining steps");
        p.lane.steps.fill(0);
        rb::Sample recorded;
        recorded.rate=24000;recorded.left.assign(48000,.5f);recorded.right.assign(48000,.25f);
        const auto clipped=rb::render(p,bank,{},48000,nullptr,nullptr,nullptr,{},&recorded);
        const auto start=size_t(std::llround(clipped.breakAt*clipped.rate));
        const auto end=size_t(std::llround(clipped.breakUntil*clipped.rate));
        check(start==18225 && end==45000 && clipped.left.size()==end && clipped.left[start-1]==0.f &&
              clipped.left[start]==.5f && clipped.right[start]==.25f && clipped.left.back()==0.f &&
              clipped.audibleHits==1,"Take audio must resample in stereo and fade out inside the exact Break window");
        p.lane.breakGainDb=-6.;p.lane.breakPan=100;
        const auto panned=rb::render(p,bank,{},48000,nullptr,nullptr,nullptr,{},&recorded);
        check(panned.breakAt==clipped.breakAt && panned.breakUntil==clipped.breakUntil &&
              panned.left[start]==0.f && std::abs(panned.right[start]-.375*std::pow(10.,-6./20.))<1.e-6,
              "Break volume and pan must move and scale its stereo source without changing timing");
        p.lane.breakGainDb=0.;p.lane.breakPan=0;
        for(size_t i=0;i<recorded.left.size();++i)
            recorded.left[i]=float(i)/float(recorded.left.size());
        p.lane.breakPlayback={25,75,2.,false};
        const auto forward=rb::render(p,bank,{},48000,nullptr,nullptr,nullptr,{},&recorded);
        p.lane.breakPlayback.reverse=true;
        const auto reverse=rb::render(p,bank,{},48000,nullptr,nullptr,nullptr,{},&recorded);
        check(forward.breakUntil==clipped.breakUntil && reverse.breakUntil==clipped.breakUntil &&
              forward.left.size()==start+24000 && reverse.left.size()==forward.left.size() &&
              forward.left[start+500]==recorded.left[12000+500] &&
              reverse.left[start+500]==recorded.left[35999-500] &&
              forward.left.back()==0.f && reverse.left.back()==0.f,
              "Source trimming, speed and reverse must stay within the selected clip slice and grid window");
        p.lane.steps[3]=2;
        p.lane.breakMuted=true;
        const auto muted=rb::render(p,bank,{},48000,nullptr,nullptr,nullptr,{},&recorded);
        check(muted.breakAt<0. && muted.lane.breakMuted && muted.lane.handoff==4 && muted.lane.breakEnd==8 &&
              muted.scene.hits.size()==1 && muted.scene.hits[0].stepIndex==3,
              "Muting must bypass the Break source and bring back the ball in its range");
        p.lane.breakMuted=false;p.lane.breakPlayback={};p.lane.steps.fill(0);
        p.lane.handoff=16;p.lane.breakEnd=1;
        p.lane.steps[0]=1;p.lane.steps[15]=2;
        const auto wrapped=rb::render(p,bank,{},48000,nullptr,nullptr,nullptr,{},&recorded);
        constexpr size_t loopFrames=90000, tailStart=85725, headEnd=6975;
        const double heardAtHead=(loopFrames-tailStart)*.5/double(recorded.left.size());
        check(wrapped.scene.hits.empty() && wrapped.left.size()==loopFrames &&
              std::llround(wrapped.breakAt*48000)==tailStart &&
              std::llround(wrapped.breakUntil*48000)==loopFrames+headEnd &&
              std::abs(wrapped.left[0]-heardAtHead)<1.e-6 && wrapped.left[headEnd]==0.f &&
              wrapped.left[tailStart-1]==0.f && wrapped.left.back()>0.f,
              "A Break across Step 01 must continue its source and replace balls on both sides of the seam");
        p.lane.breakMuted=true;
        const auto audition=rb::renderBreakPreview(p.lane,128.,48000.,&recorded,nullptr);
        check(audition.left.size()==loopFrames-tailStart+headEnd &&
              std::equal(wrapped.left.begin()+tailStart,wrapped.left.end(),audition.left.begin()) &&
              std::equal(wrapped.right.begin(),wrapped.right.begin()+headEnd,audition.right.begin()+loopFrames-tailStart),
              "Audition must play a wrapped Break continuously from its onset, even when muted in the loop");
    }
    {
        rb::Params p;p.lane.enabled=true;p.lane.steps.fill(0);
        p.lane.steps[1]=p.lane.steps[4]=p.lane.steps[10]=1;
        p.lane.fxMask[1]=rb::LaneStutter|rb::LaneRing;
        p.lane.fxMix[1]=58;
        p.lane.fxMask[4]=0;
        p.lane.fxMask[10]=rb::LaneReverse;
        p.lane.fxMix[10]=65;p.lane.fxReverse[10]=1;
        p.glitch.chance=0.;
        auto t=rb::render(p,bank,{},48000);
        check(t.scene.hits.size()==3,"FX changed lane hit count");
        check(t.scene.hits[0].glitched && !t.scene.hits[1].glitched && t.scene.hits[2].glitched,
              "Explicit FX must bypass global Chance, and Dry must be clean");
        auto at=[&](double time){return std::find_if(t.visuals.begin(),t.visuals.end(),[&](const auto& m){return m.t==time;});};
        auto first=at(.125),mid=at(.5);
        check(first!=t.visuals.end() && (first->shape&rb::HitRing) && (first->shape&rb::HitStutter) &&
              mid!=t.visuals.end() && mid->shape==rb::HitPulse,"Cell effect combinations leaked to another hit");
        check(std::any_of(t.visuals.begin(),t.visuals.end(),[](const auto& h){return h.t<1.25 && h.t>1.1 && (h.shape&rb::HitInward);}),
              "Step reverse mode failed to preserve pre-impact swell");
        p.lane.fxMix[1]=0;
        check(!rb::render(p,bank,{},48000).scene.hits[0].glitched,"Zero cell wet mix should be bypassed");
        check(std::size(rb::factoryLaneNames)>=50,"Factory library too small");
        size_t beats=0,panned=0,centered=0,breaks=0;
        for(size_t i=0;i<std::size(rb::factoryLaneNames);++i) {
            const auto f=rb::factoryLane(i);p.lane=f.lane;p.glitch=f.fx;
            const auto distributed=std::any_of(f.lane.pan.begin(),f.lane.pan.end(),[](int value){return value!=0;});
            if(distributed) ++panned;else ++centered;
            check(std::all_of(f.lane.pan.begin(),f.lane.pan.end(),[](int value){return std::abs(value)<=30;}),
                  "Factory Pan should stay subtle");
            p.lane.drumsEnabled=f.drums;p.lane.drumKit=f.kit;p.lane.drumMasks=f.drumMasks;p.lane.laneMute=f.laneMute;
            auto take=rb::render(p,bank,{},48000);
            check(take.audibleHits>=1 && !take.left.empty() && take.lane.handoff==f.lane.handoff,"Factory preset must be playable");
            if(f.lane.hasBreak()) {
                ++breaks;
                check(f.lane.breakEnd>=f.lane.handoff && f.lane.breakEnd<f.lane.count() &&
                      take.breakUntil>take.breakAt &&
                      std::any_of(take.scene.hits.begin(),take.scene.hits.end(),
                          [&](const auto& hit){return hit.stepIndex>=f.lane.breakEnd;}),
                      "Factory Break presets must define an interval and resume the ball pattern afterward");
            }
            if(f.drums) {
                ++beats;
                check(take.drumHits>4 && (f.laneMute?take.scene.hits.empty():true),"Beat has no drums or solo leaks billiards");
            }
        }
        check(beats>=24,"Insufficient independent drum patterns");
        check(breaks==2,"Both Break presets should be present");
        check(panned>=5 && centered>=5,"The preset library should include both spatial and centered patterns");
        rb::LaneSettings extended;
        extended.length=7;extended.division=11;extended.swing=75.;
        extended.handoff=5;extended.breakEnd=7;
        extended.steps.fill(1);
        const auto triplets=rb::traceLane(extended,120.);
        const auto boundary=rb::breakWindow(extended,120.,48000.);
        check(std::abs(triplets.stop-7./6.)<1.e-9 && std::abs(triplets.hits[1].t-.25)<1.e-9 &&
              extended.startsOnBeat(3) && !extended.startsOnBeat(2) &&
              boundary.start==32000 && boundary.end==56000 && boundary.loop==56000,
              "Swung triplets and Break must share the exact odd-length loop boundary");
        extended.division=16;
        check(extended.beatStep()==6. && extended.startsOnBeat(1),"Dotted whole note lost its beat markers");
        rb::Params slowDrums;
        slowDrums.lane=extended;slowDrums.lane.enabled=true;slowDrums.lane.length=16;
        slowDrums.lane.steps.fill(0);slowDrums.lane.handoff=0;
        slowDrums.lane.drumsEnabled=true;slowDrums.lane.drumMasks[0]=1u<<15;
        slowDrums.bpm=30.;
        const auto lateDrum=rb::render(slowDrums,bank,{},1000.);
        check(lateDrum.drumHits==1 && lateDrum.scene.stop==192.,"Long divisions dropped the last drum hit");
        extended.length=1;
        check(rb::rollLane(extended,42,1).steps[0]>0,"Rolling a full one-step grid must terminate with a ball");
        rb::LaneSettings rhythms;
        rhythms.length=3;rhythms.swing=75.;
        rhythms.steps[0]=2;rhythms.steps[1]=3;rhythms.steps[2]=4;
        rhythms.rhythms[0]=rb::LaneRhythm::triplet;
        rhythms.rhythms[1]=rhythms.rhythms[2]=rb::LaneRhythm::dotted;
        rhythms.semitones[0]=5;rhythms.gainDb[0]=-4.;rhythms.pan[0]=-30;
        const auto repeated=rb::traceLane(rhythms,120.);
        constexpr std::array times{0.,.0625,.125,.1875,.234375,.25,.34375};
        check(repeated.hits.size()==times.size() && repeated.stop==.375,
              "Per-ball rhythms must keep the original loop length");
        for(size_t i=0;i<times.size();++i)
            check(std::abs(repeated.hits[i].t-times[i])<1.e-9,"Ratchets must fit before the next swung step or loop boundary");
        for(int i=0;i<3;++i) {
            const auto& hit=repeated.hits[size_t(i)];
            check(hit.stepIndex==0 && hit.material==1 && hit.transpose==5 && hit.gainDb==-4. && hit.pan==-30,
                  "Every sub-hit should carry the selected ball's sound settings");
        }
        p.lane=rb::LaneSettings{};
        p.lane.enabled=true;p.sync=true;p.bpm=128.;p.lane.length=8;p.lane.swing=62;
        p.lane.steps.fill(0);p.lane.drumsEnabled=true;
        p.lane.drumMasks={2,2,2,2};
        const auto drums=rb::render(p,bank,{},48000);
        check(drums.drumHits==4 && drums.scene.hits.empty() && drums.left.size()>=45000 &&
            std::all_of(drums.left.begin(),drums.left.begin()+6975,[](float x){return x==0.f;}) &&
            std::any_of(drums.left.begin()+6975,drums.left.begin()+7350,[](float x){return std::abs(x)>.001f;}),
            "Four drum rows must overlap on the same swung step");
        p.lane.steps[1]=1;
        const auto layer=rb::render(p,bank,{},48000);
        check(layer.audibleHits==5 && layer.left!=drums.left,"Drums and billiards must layer");
        p.lane.laneMute=true;
        check(rb::render(p,bank,{},48000).left==drums.left,"Drum isolation leaked material audio");
        p.lane.laneMute=false;
        p.lane.steps[3]=rb::types+2; // accented Wood
        p.lane.materialMix.muted=1u; // Glass
        p.lane.drumMix.muted=1u;     // Kick
        const auto partial=rb::render(p,bank,{},48000);
        check(partial.drumHits==3 && partial.scene.hits.size()==1 && partial.scene.hits.front().material==1 &&
              partial.lane.steps==p.lane.steps && partial.lane.drumMasks==p.lane.drumMasks,
              "Track mute removed the program or left a muted track audible");
        p.lane.drumMix.soloed=4u; // Hat
        const auto hat=rb::render(p,bank,{},48000);
        check(hat.drumHits==1 && hat.scene.hits.empty(),"A soloed drum row must isolate that row");
        p.lane.materialMix.soloed=2u; // Wood
        const auto pair=rb::render(p,bank,{},48000);
        check(pair.drumHits==1 && pair.scene.hits.size()==1 && pair.scene.hits.front().material==1,
              "Solos across both groups should play together");
        p.lane.drumMute=true;
        check(rb::render(p,bank,{},48000).drumHits==0,"Drum group Mute must override a row Solo");
        p.lane.drumMute=false;
        p.lane.materialMix={};p.lane.drumMix={};
        p.lane.drumMix.solo=true;
        check(rb::render(p,bank,{},48000).left==drums.left,"Drum group Solo should isolate the full rack");
        p.lane.drumMix.solo=false;p.lane.materialMix.solo=true;
        p.lane.handoff=5;
        const auto fullRelay=rb::render(p,bank,{},48000);
        p.lane.materialMix.solo=false;
        p.lane.materialMix.soloed=1u; // Glass only, not the printed Break.
        const auto glassOnly=rb::render(p,bank,{},48000);
        check(fullRelay.breakScene && !glassOnly.breakScene && glassOnly.drumHits==0 &&
              glassOnly.scene.hits.size()==1 && glassOnly.scene.hits.front().material==0,
              "A material solo must isolate that live row, not partially remix the printed Break");
        p.lane.materialMix.solo=true;
        const auto ballsSolo=rb::render(p,bank,{},48000);
        check(ballsSolo.breakScene && ballsSolo.breakScene->hits.size()==fullRelay.breakScene->hits.size() &&
              ballsSolo.drumHits==0,"The Balls group solo should include the independent Break audio");

    }
#include "Round2Resample.inc"
    std::cout<<"PASS: 30 samples, 360 angles, sync, speed loss, decay, shuffle, custom stereo, determinism, four glitch modes, wet/odds bypass, timed repeats and tail, swept multi-ball dynamics, all cross modes, toys, fill duration, exact anchors, geometry lock, called outcomes, groove, selective tuning, all six rail sockets, 60 new stereo voices, palette bypass, hybrid attack, custom priority, reverse lead parity, effect markers and bounded intro, exact Step Lane, accents, rests, 8/16 and manual BPM\n";
}
