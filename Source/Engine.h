#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <random>
#include <utility>
#include <vector>
#include "DrumBank.h"
#include "PitchedResampler.h"

namespace rb {
constexpr double pi = 3.14159265358979323846, width = 1.6, height = 1., radius = .019;
constexpr int types = 5;
inline constexpr int rackBallLimit=21,factorySampleCount=6,materialSlotCount=10;
constexpr std::array<const char*, types> names {"Glass", "Wood", "Iron", "Ceramic", "Rubber"};
struct V {
    double x{}, y{};
    V operator+(V b) const { return {x+b.x,y+b.y}; }
    V operator-(V b) const { return {x-b.x,y-b.y}; }
    V operator*(double s) const { return {x*s,y*s}; }
    double dot(V b) const { return x*b.x+y*b.y; }
    double len() const { return std::hypot(x,y); }
};
struct Pad { V p; double r; int material; bool passThrough=false; };
constexpr std::array<Pad, 6> pads {{{{.56,.28},.088,0},{{.69,.75},.103,1},{{1.13,.40},.113,2},
    {{1.34,.75},.073,3},{{.31,.52},.060,4},{{1.37,.20},.063,0}}};
constexpr V start {.22,.76};
struct Glitch {
    bool stutter=false, reverse=false, crush=false, ring=false, reverseLead=false;
    double mix=.78, chance=.80, crushAmount=.66, ringHz=360, bpm=120;
    int repeats=4, step=2;
    bool bypassed=false;
    bool enabled() const {return !bypassed && mix>0 && chance>0 && (stutter||reverse||crush||ring);}
    double stepSeconds() const {
        constexpr std::array<double,5> quarterFractions{.5,.25,.125,.0625,.03125};
        return 60./std::clamp(bpm,30.,320.)*quarterFractions[size_t(std::clamp(step,0,4))];
    }
};
struct BreakSettings {
    bool enabled=false; int balls=15; int mode=0; double depth=.72, friction=.69;
    std::array<int,rackBallLimit> ballMaterials{}; // Zero follows the rack; 1–5 override the ball's sound.
    bool railPockets=false, pocketSound=false;
};
struct FillSettings {
    bool enabled=false, accent=false, glass=false, prism=false, pocket=false;
    int division=1, density=7;
    double beats() const {constexpr double steps[]{.5,1.,2.,4.};return steps[std::clamp(division,0,3)];}
};
inline constexpr std::array<V,6> pocketSlots{{{.034,.034},{.8,.034},{1.566,.034},
    {.034,.966},{.8,.966},{1.566,.966}}};
inline constexpr double railPocketSinkSeconds=.13;
inline constexpr std::array<V,3> pocketDefaults{{pocketSlots[3],pocketSlots[5],pocketSlots[1]}};
struct PlaySettings {
    bool call=false, key=false;
    int target=1, groove=0, root=0, scale=0;
    double strength=.70;
    std::array<V,3> pockets=pocketDefaults;
};
inline bool inScale(int interval,int scale) {
    constexpr unsigned masks[]{(1<<0)|(1<<7), (1<<0)|(1<<2)|(1<<4)|(1<<5)|(1<<7)|(1<<9)|(1<<11),
       (1<<0)|(1<<2)|(1<<3)|(1<<5)|(1<<7)|(1<<8)|(1<<10), (1<<0)|(1<<3)|(1<<5)|(1<<7)|(1<<10)};
    return (masks[std::clamp(scale,0,3)] & (1u<<((interval%12+12)%12)))!=0;
}
inline double tunedHz(double hz, const PlaySettings& p) {
    if(!p.key) return hz;
    const double note=69.+12.*std::log2(hz/440.);
    const int nearest=int(std::lround(note));
    double distance=1.e9;int best=nearest;
    for(int n=nearest-12;n<=nearest+12;++n)
        if(inScale(n-p.root,p.scale) && std::abs(n-note)<distance) {distance=std::abs(n-note);best=n;}
    return 440.*std::exp2((best-69)/12.);
}
// Lane values: 0 = rest, 1..types = normal hit, types+1..2*types = accent.
enum LaneFxBits { LaneStutter=1,LaneReverse=2,LaneCrush=4,LaneRing=8 };
struct LaneMix {
    bool solo=false;
    unsigned muted=0,soloed=0;
};
inline constexpr unsigned allLaneMaterials=(1u<<types)-1u, allDrumRows=(1u<<4)-1u;
inline constexpr int followRackPalette=-1;
inline constexpr double defaultHybridMix=.62;
struct BreakPlayback {
    int in=0,out=100;
    double speed=1.;
    bool reverse=false;
    bool isDefault() const {return in==0 && out==100 && std::abs(speed-1.)<1.e-6 && !reverse;}
    bool operator==(const BreakPlayback& other) const {
        return in==other.in && out==other.out && speed==other.speed && reverse==other.reverse;
    }
};
enum class DivisionFeel { straight, triplet, dotted };
struct LaneDivision {
    const char* label;
    int note;
    DivisionFeel feel=DivisionFeel::straight;
    constexpr int numerator() const {
        return feel==DivisionFeel::triplet?8:feel==DivisionFeel::dotted?6:4;
    }
    constexpr int denominator() const {
        return note*(feel==DivisionFeel::triplet?3:1);
    }
};
// The first three entries retain the original preset and automation indices.
inline constexpr std::array<LaneDivision,24> laneDivisions{{
    {"1/8",8},{"1/16",16},{"1/32",32},
    {"1/1",1},{"1/2",2},{"1/4",4},{"1/64",64},{"1/128",128},
    {"1/1 T",1,DivisionFeel::triplet},{"1/2 T",2,DivisionFeel::triplet},
    {"1/4 T",4,DivisionFeel::triplet},{"1/8 T",8,DivisionFeel::triplet},
    {"1/16 T",16,DivisionFeel::triplet},{"1/32 T",32,DivisionFeel::triplet},
    {"1/64 T",64,DivisionFeel::triplet},{"1/128 T",128,DivisionFeel::triplet},
    {"1/1 D",1,DivisionFeel::dotted},{"1/2 D",2,DivisionFeel::dotted},
    {"1/4 D",4,DivisionFeel::dotted},{"1/8 D",8,DivisionFeel::dotted},
    {"1/16 D",16,DivisionFeel::dotted},{"1/32 D",32,DivisionFeel::dotted},
    {"1/64 D",64,DivisionFeel::dotted},{"1/128 D",128,DivisionFeel::dotted}
}};
inline constexpr int legacyLaneDivisionCount=3;
inline constexpr int maxLaneSteps=16;
enum class LaneRhythm { single, triplet, dotted };
inline constexpr const char* laneRhythmLabels[]{"Single","Triplet","Dotted"};

struct LaneSettings {
    bool enabled=false;
    int length=16, division=1, tone=0, handoff=0; // 0 = off; otherwise the one-based first physics slot
    int breakEnd=0; // Inclusive one-based end. An earlier end wraps. Zero retains the legacy full shot.
    bool breakMuted=false;
    double breakGainDb=0.;
    int breakPan=0;
    BreakPlayback breakPlayback;
    double swing=50.;
    std::array<int,16> semitones{};
    std::array<int,16> pan{};
    static constexpr std::array<int,16> inherit() {
        std::array<int,16> a{};
        for(auto& v:a) v=-1;
        return a;
    }
    std::array<int,16> fxMask=inherit(),fxMix=inherit(),fxReverse=inherit();
    std::array<int,16> paletteOverrides=inherit(); // Follow the rack or select a built-in bank for this ball.
    std::array<LaneRhythm,16> rhythms{};
    bool drumsEnabled=false, laneMute=false, drumMute=false;
    LaneMix materialMix, drumMix;
    int drumKit=0;
    double drumLevel=.82;
    std::array<uint16_t,4> drumMasks{};
    std::array<double,16> gainDb{};
    double effectiveGain(int i) const {
        return gainDb[size_t(i)]+(steps[size_t(i)]>types?20.*.34*std::log10(1./.48):0.);
    }
    std::array<int,16> steps{2,0,0,0,0,0,1,0,0,0,3,0,0,4,0,6};
    int count() const {return std::clamp(length,1,maxLaneSteps);}
    bool hasBreak() const {return handoff>0 && handoff<=count();}
    bool playsBreak() const {return hasBreak() && !breakMuted;}
    int breakLastStep() const {return breakEnd>0?std::min(breakEnd,count()):count();}
    bool breakWraps() const {return hasBreak() && breakLastStep()<handoff;}
    bool breakCovers(int step) const {
        if(!hasBreak()) return false;
        const bool afterStart=step+1>=handoff, throughEnd=step<breakLastStep();
        return breakWraps()?afterStart||throughEnd:afterStart&&throughEnd;
    }
    double gridIndex(int index) const {
        return index+(index%2 && index<count()?(std::clamp(swing,50.,75.)-50.)*.02:0.);
    }
    const LaneDivision& noteDivision() const {
        return laneDivisions[size_t(std::clamp(division,0,int(laneDivisions.size())-1))];
    }
    double beatStep() const {
        const auto& timing=noteDivision();
        return double(timing.numerator())/timing.denominator();
    }
    bool startsOnBeat(int step) const {
        const auto& timing=noteDivision();
        return step*timing.numerator()%timing.denominator()==0;
    }
};
struct LaneAudibility { unsigned materials,drums; bool breakClip; };
inline LaneAudibility laneAudibility(const LaneSettings& lane) {
    const unsigned materials=lane.laneMute?0u:allLaneMaterials&~lane.materialMix.muted;
    const unsigned drums=lane.drumsEnabled&&!lane.drumMute?allDrumRows&~lane.drumMix.muted:0u;
    const unsigned soloMaterials=materials&lane.materialMix.soloed, soloDrums=drums&lane.drumMix.soloed;
    const bool breakAvailable=lane.playsBreak() && !lane.laneMute;
    const bool soloBalls=(materials!=0 || breakAvailable) && lane.materialMix.solo;
    const bool soloRack=drums!=0 && lane.drumMix.solo;
    if(!(soloMaterials||soloDrums||soloBalls||soloRack)) return {materials,drums,breakAvailable};
    // Break is a printed clip on the Balls bus, not five live material tracks.
    return {soloMaterials?soloMaterials:soloBalls?materials:0u,soloDrums?soloDrums:soloRack?drums:0u,
            breakAvailable&&soloBalls};
}
inline Glitch laneGlitch(const LaneSettings& lane,int index,Glitch fx) {
    if(index<0 || index>=16) return fx;
    const auto i=size_t(index);
    const auto mask=lane.fxMask[i];
    if(mask>=0) {
        fx.stutter=bool(mask&LaneStutter);fx.reverse=bool(mask&LaneReverse);
        fx.crush=bool(mask&LaneCrush);fx.ring=bool(mask&LaneRing);
        fx.chance=1.; // explicit cell FX is intentional, not rolled by global odds
    }
    if(lane.fxMix[i]>=0) fx.mix=std::clamp(lane.fxMix[i],0,100)*.01;
    if(lane.fxReverse[i]>=0) fx.reverseLead=lane.fxReverse[i]>0;
    return fx;
}
inline uint32_t laneHash(uint32_t x) {
    x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;x^=x>>16;
    return x;
}
inline int laneVariant(int tone,int m) {
    return tone==0?m%6:int(laneHash(uint32_t(tone)+uint32_t(m+1)*0x9e3779b9u)%6);
}
inline bool laneUsesSynthLayer(int tone,size_t material) {
    return tone==0?material%3!=1:laneHash(uint32_t(tone)+uint32_t(material)*531u)%100<64;
}
inline LaneSettings rollLane(LaneSettings current,uint32_t seed,int face) {
    // Faces correspond to a sparse answer, offbeats, skips, push, ratchet, or a late fill.
    constexpr int anchors[6][6]={{2,8,14,-1,-1,-1},{2,6,10,14,-1,-1},{0,3,8,11,14,-1},
        {1,5,7,10,13,15},{2,3,7,10,11,15},{4,9,11,12,14,15}};
    std::mt19937 dice(seed);
    const int count=current.count(), groove=std::clamp(face,1,6)-1;
    auto out=current;
    out.tone=1+int(dice()%65535);
    if(out.tone==current.tone) out.tone=1+out.tone%65535;
    bool active[16]{};
    const int phase=int(dice()%3)-1;
    for(auto base:anchors[groove]) {
        if(base<0) break;
        const int jitter=dice()%5==0?int(dice()%3)-1:0;
        active[std::clamp((base+phase+jitter)*count/16,0,count-1)]=true;
    }
    int accents=-1, first=-1, occupied=0;
    for(int i=0;i<count;++i) if(active[i]) {if(first<0)first=i;accents=i;++occupied;}
    if(occupied<2) {
        int add=(std::max(first,0)+count/2)%count;
        active[add]=true;accents=std::max(first,add);
    }
    bool sameRhythm=true;
    for(int i=0;i<count;++i) if(active[i]!=(current.steps[size_t(i)]>0)) sameRhythm=false;
    if(sameRhythm && std::find(active,active+count,false)!=active+count) {
        const int start=int(dice()%count);
        int dest=start;
        while(active[dest]) dest=(dest+1)%count;
        active[accents]=false;active[dest]=true;accents=dest;
    }
    const int material=1+int(dice()%types);
    int other=1+int(dice()%(types-1));if(other>=material)++other;
    for(int i=0,n=0;i<count;++i) {
        out.steps[size_t(i)]=active[i]?(i==accents?other+types:((n++%3)==2?1+int(dice()%types):material)):0;
        if(!active[i] || current.steps[size_t(i)]==0) {
            out.pan[size_t(i)]=0;
            out.paletteOverrides[size_t(i)]=followRackPalette;
            out.rhythms[size_t(i)]=LaneRhythm::single;
        }
    }
    return out;
}
inline constexpr V laneStart{.055,.50}, laneEnd{1.555,.50};
inline V laneSlot(int i,int count) {
    return {.106+(laneEnd.x-.106)*i/count,.50};
}
inline double laneLaunch(double ppq) {
    return std::ceil(ppq-1.e-8);
}
struct Params { int palette=0; double paletteMix=defaultHybridMix; Glitch glitch; FillSettings fill; PlaySettings play; BreakSettings rack; double angle=-21, power=.65, speed=1, elasticity=.74, pitch=-7, volume=.52, dark=.60, bpm=120; bool sync=true, shuffle=false; uint32_t seed=42; LaneSettings lane; std::array<Pad,pads.size()> targets=pads; std::array<int,types> materialSlots{-1,-1,-1,-1,-1}; };
using Bank = std::array<std::array<Ref,6>, types>;
using Custom = std::array<Ref,types>;
enum class RackSampleSource { imported, factory, silent };
struct RackSampleChoice {
    RackSampleSource source;
    int variant=-1; // -1 resolves to the scene's automatic factory variant.
};
inline RackSampleChoice rackSampleChoice(int slot,const Ref& imported) {
    if(imported) return {RackSampleSource::imported};
    if(slot>=factorySampleCount) return {RackSampleSource::silent};
    return {RackSampleSource::factory,slot};
}
inline const Ref& factoryVoice(const Bank& bank,const Bank* synth,const Bank* texture,size_t material,size_t variant,int palette) {
    const auto* alternate=palette==1?synth:palette==2?texture:nullptr;
    if(alternate && (*alternate)[material][variant]) return (*alternate)[material][variant];
    return bank[material][variant];
}
struct Hit { double t; V p; int material; double impact; bool glitched=false; int other=-1; bool pair=false; int a=-1,b=-1; bool capture=false, prism=false, anchor=false; int payoff=-1; int stepIndex=-1; int transpose=0; double gainDb=0.; int pan=0; };
struct PathPoint { double t; V p; };
constexpr int maxBodies=rackBallLimit+1;
constexpr V breakStart{.22,.50};
constexpr double prismX=.695, prismLow=.30, prismHigh=.70, pocketRadius=.102;
constexpr V pocketCenter{1.465,.79};

struct Body { V p,v; double radius,mass; int material; int label=0; };
struct Frame { std::array<V,maxBodies> positions{}; };
struct Scene {
    std::vector<Hit> hits; std::vector<PathPoint> points; double stop{};
    std::vector<Body> bodies;
    std::vector<Frame> frames;
    std::array<double,maxBodies> gone{}, prismAt{};
    std::array<int,maxBodies> pocketAt{};
    bool hasPrism=false, hasPocket=false;
    int called=-1; bool sunk=false;
    std::array<V,3> bags=pocketDefaults;
    std::array<Pad,pads.size()> targets=pads;
    double lastRailPocketTime() const {
        double last=-1.;
        for(size_t i=0;i<bodies.size();++i)
            if(pocketAt[i]>=0) last=std::max(last,gone[i]);
        return last;
    }
};
inline Scene traceLane(const LaneSettings& lane,double bpm) {
    Scene s;
    const double step=lane.beatStep()*60./std::clamp(bpm,30.,320.);
    const int count=lane.count();
    // Same time map for the playhead path and the actual collision render.
    for(int i=0;i<count;++i) {
        const auto point=laneSlot(i,count);
        const auto time=lane.gridIndex(i)*step;
        s.points.push_back({time,point});
        const int v=std::clamp(lane.steps[size_t(i)],0,2*types);
        if(v) {
            Hit h{time,point,(v-1)%types,v>types?1.:.48};
            h.stepIndex=i;
            h.transpose=std::clamp(lane.semitones[size_t(i)],-48,48);
            h.gainDb=std::clamp(lane.gainDb[size_t(i)],-36.,6.);
            h.pan=std::clamp(lane.pan[size_t(i)],-100,100);
            s.hits.push_back(h);
            const auto rhythm=lane.rhythms[size_t(i)];
            if(rhythm!=LaneRhythm::single) {
                const auto span=lane.gridIndex(i+1)*step-time;
                const bool triplet=rhythm==LaneRhythm::triplet;
                h.t=time+span*(triplet?1./3.:.75);
                s.hits.push_back(h);
                if(triplet) {
                    h.t=time+span*(2./3.);
                    s.hits.push_back(h);
                }
            }
        }
    }
    s.stop=count*step;
    s.points.push_back({s.stop,laneEnd});
    return s;
}
inline int wallMaterial(int side, V p) {
    const auto f=side<2 ? p.y : p.x/width;
    return (side + std::clamp(int(f*3),0,2))%types;
}
inline Scene trace(Params p) {
    Scene s; s.targets=p.targets;s.points.push_back({0,start});
    std::mt19937 rnd(p.seed);
    auto pos=start;
    double factor = p.sync ? std::clamp(p.bpm,30.,320.)/120. : 1.;
    double a=p.angle*pi/180., elapsed=0, velocity=(.90+p.power*4.75)*p.speed*factor;
    V v {std::cos(a)*velocity,std::sin(a)*velocity};
    for(int bounces=0; bounces<33 && elapsed<8.0 && v.len()>.22*factor;) {
        double dt=8.0-elapsed;
        V n{}; int wall=-1; const Pad* target=nullptr;
        auto testWall=[&](double time,V normal,int w) {
            if(time>1.e-7 && time<dt) {dt=time; n=normal; wall=w; target=nullptr;}
        };
        if(v.x < -1.e-7) testWall((radius-pos.x)/v.x,{1,0},0);
        if(v.x >  1.e-7) testWall((width-radius-pos.x)/v.x,{-1,0},1);
        if(v.y < -1.e-7) testWall((radius-pos.y)/v.y,{0,1},2);
        if(v.y >  1.e-7) testWall((height-radius-pos.y)/v.y,{0,-1},3);
        for(const auto& pad:s.targets) {
            auto d=pos-pad.p; auto b=d.dot(v); auto vv=v.dot(v); auto rr=pad.r+radius;
            auto discriminant=b*b-vv*(d.dot(d)-rr*rr);
            if(b>=0 || discriminant<=0) continue;
            auto t=(-b-std::sqrt(discriminant))/vv;
            if(t>1.e-7 && t<dt) {dt=t; n=(pos+v*t-pad.p)*(1/rr); wall=-1; target=&pad;}
        }
        elapsed+=dt; pos=pos+v*dt; s.points.push_back({elapsed,pos});
        if(wall<0 && target==nullptr) break;
        int m=target ? target->material : wallMaterial(wall,pos);
        if(p.shuffle) m=int(rnd()%types);
        s.hits.push_back({elapsed,pos,m,std::clamp(std::abs(v.dot(n))/velocity,.05,1.)});
        if(target && target->passThrough) continue;
        ++bounces;
        v=(v-n*(2*v.dot(n)))*p.elasticity;
        pos=pos+n*1.e-5;
    }
    s.stop=elapsed; return s;
}
inline std::vector<Body> setupBreak(int count,const std::array<int,rackBallLimit>* overrides=nullptr) {
    constexpr std::array<double,types> density{1.1,.84,1.63,1.26,.77};
    std::vector<Body> bodies{{breakStart,{},.032,2.0,3}};
    const int rackSize=std::clamp(count,3,rackBallLimit);
    for(int row=0,i=0;i<rackSize;++row) {
        for(int col=0;col<=row && i<rackSize;++col,++i) {
            const int material=(i*3+row)%types;
            const int choice=overrides?(*overrides)[size_t(i)]:0;
            const auto sound=choice>=1 && choice<=types?choice-1:material;
            const double r=.020+.002*(i%3);
            bodies.push_back({{.89+row*.052,.50+(col-row*.5)*.057},{},r,density[size_t(material)]*(r*r/(.022*.022)),sound});
        }
    }
    return bodies;
}
inline Scene traceBreak(Params p,const std::vector<Body>* gameBodies=nullptr) {
    Scene s;
    auto bs=gameBodies?*gameBodies:setupBreak(p.rack.balls,&p.rack.ballMaterials);
    if(bs.empty() || bs.size()>maxBodies) return s;
    s.bodies=bs;
    s.hasPrism=p.fill.prism;
    s.called=p.play.call?std::clamp(p.play.target,0,2):-1;s.bags=p.play.pockets;
    s.hasPocket=gameBodies||p.fill.pocket||s.called>=0;
    const auto pocket=s.called>=0?s.bags[size_t(s.called)]:pocketCenter;
    s.gone.fill(1.e9);s.prismAt.fill(1.e9);s.pocketAt.fill(-1);
    std::array<int,maxBodies> prismLeft{};

    auto store=[&](){
        Frame f;
        for(size_t i=0;i<bs.size();++i) f.positions[i]=bs[i].p;
        s.frames.push_back(f);
    };
    store();
    const double tempo=p.sync ? std::clamp(p.bpm,30.,320.)/120. : 1.;
    const double speed=(.9+4.75*p.power)*p.speed*tempo;
    const double a=p.angle*pi/180.;
    bs[0].v={std::cos(a)*speed,std::sin(a)*speed};
    const double drag=std::clamp(p.rack.friction,.25,2.5)*tempo;
    const double e=std::clamp(p.elasticity,.42,.94);
    std::mt19937 rng(p.seed^0x837b09u);
    double t=0.;
    const double tick=1./120.;
    struct Collision { double at; int a=-1,b=-1,side=-1;V normal{}; };
    auto addHit=[&](double at,V position,int m,int other,bool pair,double impulse,int first,int second) {
        const auto energy=std::clamp(impulse/(speed*.62),0.,1.);
        if(energy<.005 || s.hits.size()>=720) return;
        if(p.shuffle) {m=int(rng()%types);other=int(rng()%types);}
        bool prismatic=false;
        if(prismLeft[size_t(first)]>0) {m=0;--prismLeft[size_t(first)];prismatic=true;}
        if(second>=0 && prismLeft[size_t(second)]>0) {other=0;--prismLeft[size_t(second)];prismatic=true;}
        s.hits.push_back({at,position,m,energy,false,other,pair,first,second,false,prismatic});
    };
    for(int frame=1;frame<=1200;++frame) {
        const double end=frame*tick;
        for(int event=0; t<end-1.e-9; ++event) {
            const auto remaining=end-t;
            // With linear rolling drag shared by all balls, each trajectory is linear
            // in displacement time tau = (1-exp(-drag*t))/drag. Find the earliest root there.
            const double tauMax=-std::expm1(-drag*remaining)/drag;
            Collision hit{tauMax};
            const bool seek=event<64;
            if(seek) for(size_t i=0;i<bs.size();++i) {
                auto& b=bs[i];
                if(s.gone[i]<1.e8) continue;
                if(s.hasPrism && s.prismAt[i]>1.e8 && std::abs(b.v.x)>1.e-9) {
                    const auto q=(prismX-b.p.x)/b.v.x, y=b.p.y+b.v.y*q;
                    if(q>=0 && q<hit.at && y>=prismLow && y<=prismHigh) hit={q,int(i),-1,-2,{}};
                }
                if((s.hasPocket || p.rack.railPockets) && b.v.dot(b.v)>1.e-12) {
                    const auto vv=b.v.dot(b.v);
                    auto seekPocket=[&](V centre,double radius,int slot) {
                        const auto d=b.p-centre;const auto ap=d.dot(b.v);
                        const auto c=d.dot(d)-radius*radius;
                        const auto disc=ap*ap-vv*c;
                        if(c<=0.) hit={0.,int(i),slot,-3,{}};
                        else if(ap<0. && disc>=0.) {
                            const auto q=c/(-ap+std::sqrt(disc));
                            if(q>=0 && q<hit.at) hit={q,int(i),slot,-3,{}};
                        }
                    };
                    if(!gameBodies && s.hasPocket && (s.called<0 || !s.sunk))
                        seekPocket(pocket,pocketRadius,-1);
                    if(gameBodies || p.rack.railPockets) {
                        for(int corner=0;corner<6;++corner)
                            seekPocket(pocketSlots[size_t(corner)],corner%3==1?.051:.049,corner);
                    }
                }
                auto test=[&](double z,int side,V n) {
                    if(z>=-1.e-9 && z<=hit.at) hit={std::max(0.,z),int(i),-1,side,n};
                };
                if(b.v.x < -1.e-10) test((b.radius-b.p.x)/b.v.x,0,{1,0});
                if(b.v.x >  1.e-10) test((width-b.radius-b.p.x)/b.v.x,1,{-1,0});
                if(b.v.y < -1.e-10) test((b.radius-b.p.y)/b.v.y,2,{0,1});
                if(b.v.y >  1.e-10) test((height-b.radius-b.p.y)/b.v.y,3,{0,-1});
                for(size_t j=i+1;j<bs.size();++j) {
                    if(s.gone[j]<1.e8) continue;
                    auto& c=bs[j];
                    const auto dp=c.p-b.p, dv=c.v-b.v;
                    const double vv=dv.dot(dv), approach=dp.dot(dv), rr=b.radius+c.radius;
                    if(approach>=-1.e-12 || vv<1.e-14) continue;
                    const double d=dp.dot(dp)-rr*rr, disc=approach*approach-vv*d;
                    if(disc<=0) continue;
                    const double tau=d<=0?0.:d/(-approach+std::sqrt(disc));
                    if(tau<=hit.at) hit={tau,int(i),int(j),-1,{}};
                }
            }
            const double advance=hit.a<0?remaining:-std::log1p(-drag*hit.at)/drag;
            for(auto& b:bs) {b.p=b.p+b.v*hit.at;b.v=b.v*std::exp(-drag*advance);}
            t=std::min(end,t+advance);
            if(hit.a<0) break;
            auto& b=bs[size_t(hit.a)];
            if(hit.side==-2) {
                s.prismAt[size_t(hit.a)]=t;prismLeft[size_t(hit.a)]=3;
                continue;
            }
            if(hit.side==-3) {
                s.gone[size_t(hit.a)]=t;s.pocketAt[size_t(hit.a)]=hit.b;
                const double level=std::clamp(b.v.len()/speed,.22,.82);
                if((gameBodies || hit.b<0) && (s.hits.size()<720 || s.called>=0)) {
                    s.hits.push_back({t,b.p,b.material,level,false,-1,false,hit.a,-1,true});
                    s.hits.back().payoff=s.called;
                }
                if(hit.b<0 && s.called>=0) s.sunk=true;
                b.v={};
                continue;
            }
            if(hit.b<0) {
                const auto n=hit.normal;
                const auto vn=b.v.dot(n);
                if(vn<0) {
                    auto contact=b.p-n*b.radius;
                    addHit(t,contact,b.material,wallMaterial(hit.side,contact),false,-vn*std::sqrt(b.mass),hit.a,-1);
                    b.v=b.v-n*((1.+e)*vn); b.p=b.p+n*1.e-7;
                }
            } else {
                auto& c=bs[size_t(hit.b)];
                const auto d=c.p-b.p;const double len=d.len();
                const auto n=len>1.e-10?d*(1./len):V{1.,0.};
                const auto vrel=(c.v-b.v).dot(n);
                if(vrel<0) {
                    const auto impulse=-(1.+e)*vrel/(1./b.mass+1./c.mass);
                    addHit(t,b.p+n*b.radius,b.material,c.material,true,impulse,hit.a,hit.b);
                    b.v=b.v-n*(impulse/b.mass); c.v=c.v+n*(impulse/c.mass);
                }
                const auto push=std::max(1.e-7,(b.radius+c.radius-len)*.5+1.e-7);
                b.p=b.p-n*push;c.p=c.p+n*push;
            }
        }
        double maxV=0;
        for(auto& b:bs) {
            b.p={std::clamp(b.p.x,b.radius,width-b.radius),std::clamp(b.p.y,b.radius,height-b.radius)};
            maxV=std::max(maxV,b.v.len());
        }
        store();
        if(maxV<.026*tempo) break;
    }
    s.stop=t;
    return s;
}
inline V ballAt(const Scene& s, size_t index,double t) {
    if(s.frames.empty() || index>=s.bodies.size()) return {};
    const double pos=std::clamp(t*120.,0.,double(s.frames.size()-1));
    const auto k=size_t(pos), m=std::min(k+1,s.frames.size()-1);
    return s.frames[k].positions[index]*(1.-(pos-k))+s.frames[m].positions[index]*(pos-k);
}
inline V at(const Scene& s,double t) {
    if(s.points.empty()) return start;
    auto i=std::lower_bound(s.points.begin(),s.points.end(),t,[](const PathPoint& a,double b){return a.t<b;});
    if(i==s.points.begin()) return i->p;
    if(i==s.points.end()) return s.points.back().p;
    auto a=*(i-1); return a.p+(i->p-a.p)*std::clamp((t-a.t)/(i->t-a.t),0.,1.);
}
inline Bank makeBank() {
    constexpr double hz[types][6]={{720,1160,1840,2570,3690,5130},{166,281,425,700,1070,1690},
        {340,507,820,1250,2030,3890},{510,760,1120,1680,2840,4230},{91,161,262,383,608,970}};
    constexpr double tails[types]={.28,.063,.39,.14,.085};
    constexpr double transient[types]={.12,.29,.18,.16,.23};
    Bank bank;
    for(int m=0;m<types;++m) for(int variety=0;variety<6;++variety) {
        auto s=std::make_shared<Sample>(); auto n=int((.07+tails[m]*2.9)*s->rate);
        s->left.resize(size_t(n));
        std::mt19937 rand(uint32_t(100+m*47+variety*71));
        std::uniform_real_distribution<double> u(-1,1);
        double peak=0, z=0; std::array<double,6> fs{}, phase{};
        for(int k=0;k<6;++k) {fs[size_t(k)]=hz[m][k]*(1+.11*u(rand)+.025*(variety-2)); phase[size_t(k)]=u(rand)*.7;}
        for(int j=0;j<n;++j) {
            double t=j/s->rate,x=0; double n0=u(rand); z=.30*n0+.70*z;
            for(int k=0;k<6;++k)
                x+=std::sin(2*pi*fs[size_t(k)]*t+phase[size_t(k)])*std::exp(-t*(4.1+k*.73)/tails[m])/(1+.38*k);
            x+=transient[m]*(m==4?z:n0)*std::exp(-t*(m==0?370:175));
            x*=std::min(1.,t*6600)*std::min(1.,double(n-1-j)/96.);
            s->left[size_t(j)]=float(x); peak=std::max(peak,std::abs(x));
        }
        for(auto& x:s->left) x*=float(.76/std::max(peak,.01));
        bank[size_t(m)][size_t(variety)]=std::move(s);
    }
    return bank;
}
// Alternate profiled factory voices are original generated samples, separate from the 0.6 material bank.
inline constexpr const char* paletteNames[]{"Material","Synth","Texture","Hybrid"};
inline constexpr const char* synthNames[]{"FM Crystal","Pulse Stab","Acid Sweep","Spectral Chord","Voltage Dive"};
inline constexpr const char* textureNames[]{"Shard Cloud","Paper Static","Data Burst","Air Ribbon","Tape Drag"};
inline Bank makeAlternateBank(bool texture) {
    Bank bank;
    constexpr std::array<double,6> steps{0,7,12,-5,3,-12};
    constexpr std::array<double,types> base{349.23,174.61,87.31,261.63,130.81};
    for(int group=0;group<types;++group) for(int var=0;var<6;++var) {
        auto s=std::make_shared<Sample>();
        const double f=base[size_t(group)]*std::exp2(steps[size_t(var)]/12.);
        const double duration=texture?.28+.025*var:.48+.034*var;
        const size_t n=size_t(duration*s->rate);
        s->left.resize(n);s->right.resize(n);
        std::mt19937 gen(uint32_t((texture?86182:219422)+var*539+group*2131));
        std::uniform_real_distribution<double> rand(-1.,1.);
        double fast=0,slow=0, bp=0,lp=0,held=0,phase=0,peak=0;
        for(size_t i=0;i<n;++i) {
            const auto t=i/s->rate,w=2*pi*f*t,u=rand(gen);
            fast+=.31*(u-fast);slow+=.015*(u-slow);
            double l=0,r=0;
            if(!texture) switch(group) {
                case 0: {
                    double bend=(4.1+.41*var)*std::exp(-t*15.);
                    l=std::sin(w+bend*std::sin(w*(2.013+.09*var)))+.28*std::sin(w*.5)*std::exp(-t*4.);
                    r=std::sin(w*1.003+bend*std::sin(w*(2.009+.08*var)))+.23*std::sin(w*.5001);
                    break;
                }
                case 1: {
                    double width=.19+.19*std::sin(2*pi*(3.+var)*t)+.13*std::exp(-t*12.);
                    for(int k=1;k<=11;++k) {
                        const auto a=std::sin(pi*k*width)/k/(1.+.015*k*k);
                        l+=a*std::sin(k*w);r+=a*std::sin(k*w*1.004+.045*k);
                    }
                    l=std::tanh(l*2.2);r=std::tanh(r*2.2);
                    break;
                }
                case 2: {
                    double saw=0.;
                    for(int k=1;k<=14;++k) saw+=(k%2?1.:-1.)*std::sin(w*k)/k;
                    const double z=std::clamp(2*std::sin(pi*(280.+3200*std::exp(-t*23.))/s->rate),.02,.68);
                    lp+=z*bp;bp+=z*(saw-lp-.19*bp);
                    l=std::tanh((lp*.67+bp*.88)*1.5);r=.9*l+.1*saw;
                    break;
                }
                case 3: {
                    constexpr double ratios[]{1.,1.189207,1.498307,2.};
                    for(int k=0;k<4;++k) {
                        auto z=w*ratios[k],d=.25+.20*std::exp(-t*(9+k));
                        l+=d*std::sin(z*1.001+k*.82+.9*std::sin(z*2.002)*std::exp(-t*12));
                        r+=d*std::sin(z*.997+k*.50+.8*std::sin(z*1.997)*std::exp(-t*14));
                    }
                    break;
                }
                default: {
                    phase+=2*pi*(41+.34*f+f*2.6*std::exp(-(23.+var*3)*t))/s->rate;
                    l=std::sin(phase+.7*std::exp(-20*t)*std::sin(3.27*phase))+.13*fast*std::exp(-t*65);
                    r=.96*l+.07*std::sin(phase*1.007);
                    break;
                }
            } else switch(group) {
                case 0: {
                    auto q=t*(62.+var*5), ph=q-std::floor(q), chord=std::sin(w*(2.31+std::floor(q)*.017));
                    l=(.65*chord+.35*fast)*std::pow(std::sin(pi*ph),4.);
                    r=(.45*chord+.42*u)*std::pow(std::sin(pi*std::fmod(ph+.26,1.)),4.);
                    break;
                }
                case 1: {
                    double gate=std::pow(std::max(0.,std::sin(2*pi*(11.+var*2)*t+.62)),1.8);
                    l=(u*.41+fast*.51-slow)*(.3+.7*gate);
                    r=(fast*.8-slow*.64-u*.17)*(.38+.62*gate);break;
                }
                case 2: {
                    auto period=size_t(6+(i/211)%8+var*2);
                    if(i%period==0) held=std::round(std::sin(w*6.89+1.8*std::sin(w*2.55))*5.)/5.;
                    const double gate=std::fmod(t*(18.+var*3),1.)<.46?1.:.13;
                    l=held*gate;r=.55*held*gate+.19*std::sin(w*6.02);break;
                }
                case 3: {
                    double env=std::pow(std::sin(pi*t/duration),2);
                    auto swipe=w*(3.0+4.6*t)+.71*std::sin(w*.23);
                    l=(.44*u+.34*std::sin(swipe))*env;r=(.47*(u-fast)+.26*std::cos(swipe*.98))*env;break;
                }
                default: {
                    phase+=2*pi*(53.+f*std::pow(std::max(0.,1.-t/duration),2.9))/s->rate;
                    const double g=.6+.4*std::cos(2*pi*(8.+var)*t);
                    l=g*(.49*std::sin(phase)+.33*std::sin(4.12*phase)+.24*(fast-slow));
                    r=g*(.49*std::sin(phase*1.019)+.33*std::sin(4.17*phase)+.24*(u-fast));break;
                }
            }
            const auto e=std::min(1.,t*550)*std::exp(-t*(texture?5.6:6.7))*std::min(1.,double(n-1-i)/520.);
            s->left[i]=float(l*e);s->right[i]=float(r*e);
            peak=std::max({peak,std::abs(l*e),std::abs(r*e)});
        }
        const float g=float(.75/std::max(.02,peak));
        for(auto& x:s->left) x*=g;
        for(auto& x:s->right) x*=g;
        bank[size_t(group)][size_t(var)]=std::move(s);
    }
    return bank;
}

inline Sample hybridVoice(const Sample& attack,const Sample& color,double blend) {
    Sample o;o.rate=attack.rate;
    const auto n=std::max(attack.left.size(),size_t(std::ceil(color.left.size()*attack.rate/color.rate)));
    o.left.resize(n);o.right.resize(n);
    auto fetch=[](const Sample& src,double ix,int channel) {
        const auto& data=channel==1 && src.right.size()==src.left.size()?src.right:src.left;
        const auto k=size_t(ix);
        if(k>=data.size()) return 0.;
        return data[k]+(ix-k)*((k+1<data.size()?data[k+1]:0.f)-data[k]);
    };
    for(size_t i=0;i<n;++i) {
        const double t=i/o.rate;
        // Preserve the acoustic transient; the electronic layer blooms from 9 to 40 ms.
        const double fade=std::clamp((t-.009)/.031,0.,1.)*std::clamp(blend,0.,1.);
        const double q=i*color.rate/o.rate;
        o.left[i]=float(fetch(attack,i,0)*(1.-.78*fade)+fetch(color,q,0)*fade*.89);
        o.right[i]=float(fetch(attack,i,1)*(1.-.78*fade)+fetch(color,q,1)*fade*.89);
    }
    return o;
}

inline Sample excitePair(const Sample& a,const Sample& b,double rate,int mode,double depth,int ma,int mb,const PlaySettings& play={},double pitchRatio=1.,PitchedResampler* shared=nullptr) {
    Sample o; o.rate=rate;
    const auto n=std::min(size_t(std::llround(rate*.48)),
        size_t(std::ceil(rate*std::max(a.left.size()/a.rate,b.left.size()/b.rate))));
    o.left.resize(n);o.right.resize(n);
    depth=std::clamp(depth,0.,1.);
    PitchedResampler local;
    auto& resampler=shared?*shared:local;
    const auto* filterA=resampler.kernel(a.rate/rate);
    const auto* filterB=resampler.kernel(b.rate/rate);
    constexpr double base[types]={980.,233.,543.,710.,108.};
    double envA=0.,envB=0.,phiA=0.,phiB=.6;
    const double attack=1.-std::exp(-1./(.0015*rate)), release=1.-std::exp(-1./(.020*rate));
    const double baseA=tunedHz(base[size_t(ma)],play)/(play.key?pitchRatio:1.);
    const double baseB=tunedHz(base[size_t(mb)]*1.015,play)/(play.key?pitchRatio:1.);
    auto follow=[&](double& e,double x) {const auto v=std::abs(x);e+=(v-e)*(v>e?attack:release);};
    for(size_t i=0;i<n;++i) {
        const double ia=double(i)*a.rate/rate, ib=double(i)*b.rate/rate;
        const auto [al,ar]=resampler.read(a.left,a.right,ia,filterA);
        const auto [bl,br]=resampler.read(b.left,b.right,ib,filterB);
        const double x=(al+ar)*.5, y=(bl+br)*.5;
        double l=.65*(al+bl), r=.65*(ar+br);
        if(mode>0 && depth>0.) {
            double wetL=l,wetR=r;
            if(mode==1) { // AM: use the other object's rectified envelope rather than its sign.
                follow(envA,x);follow(envB,y);
                wetL=.80*(al*std::clamp(envB*4,0.,1.)+bl*std::clamp(envA*4,0.,1.));
                wetR=.80*(ar*std::clamp(envB*4,0.,1.)+br*std::clamp(envA*4,0.,1.));
            } else if(mode==2) { // Signed multiplication produces material-dependent sum/difference frequencies.
                wetL=std::tanh(3.4*al*bl); wetR=std::tanh(3.4*ar*br);
            } else if(mode==3) {
                // True FM between sample-driven material resonators: integrate instantaneous frequencies.
                follow(envA,x);follow(envB,y);
                const auto advance=[&](double& phase,double hz) {
                    phase=std::remainder(phase+2*pi*std::clamp(hz,12.,.37*rate)/rate,2*pi);
                };
                advance(phiA,baseA+std::clamp(y*5.,-1.,1.)*(play.key?(130.+800.*depth):(450.+3100.*depth)));
                advance(phiB,baseB+std::clamp(x*5.,-1.,1.)*(play.key?(105.+540.*depth):(280.+2000.*depth)));
                const double fa=std::sin(phiA)*std::min(.72,4.1*envA);
                const double fb=std::sin(phiB)*std::min(.72,4.1*envB);
                wetL=.68*fa+.42*fb;wetR=.42*fa+.68*fb;
            }
            l+=(wetL-l)*depth;r+=(wetR-r)*depth;
        }
        o.left[i]=float(l);o.right[i]=float(r);
    }
    return o;
}
inline double fillStart(double ppq,double barStart,double barBeats,double leadBeats) {
    return barStart + std::ceil((ppq+leadBeats-barStart-1.e-8)/barBeats)*barBeats - leadBeats;
}
inline void applyGroove(std::vector<Hit>& hits,double anchor,const PlaySettings& p) {
    if(p.groove==0 || p.strength<=0. || hits.size()<2) return;
    std::vector<size_t> accents;
    for(size_t i=0;i+1<hits.size();++i) if(!hits[i].capture) accents.push_back(i);
    std::stable_sort(accents.begin(),accents.end(),[&](size_t a,size_t b){return hits[a].impact>hits[b].impact;});
    accents.resize(std::min(size_t(3),accents.size()));
    std::sort(accents.begin(),accents.end());
    constexpr double grids[3][7]={{.125,.375,.50,.625,.75,.875,.9375},
      {1./6,2./6,3./6,4./6,5./6,5./6,5./6},
      {.167,.25,.417,.50,.667,.75,.917}};
    const auto sep=std::min(.006,anchor*.035);
    for(auto i:accents) {
        auto& h=hits[i];
        const double lo=i==0?anchor*.025:hits[i-1].t+sep;
        const double hi=std::min(anchor*.94,hits[i+1].t-sep);
        if(lo>hi) continue;
        const double proposed=h.t;
        double best=proposed,delta=1.e9;
        for(auto point:grids[std::clamp(p.groove,1,3)-1]) {
            auto t=point*anchor;
            if(std::abs(t-proposed)<delta) {delta=std::abs(t-proposed);best=t;}
        }
        h.t=std::clamp(proposed+(best-proposed)*p.strength,lo,hi);
    }
}
inline std::vector<Hit> arrange(const Scene& scene,const Params& p,double& anchor) {
    anchor=0;
    if(scene.hits.empty()) {
        if(scene.called<0) return {};
        if(p.fill.enabled) anchor=p.fill.beats()*60./std::clamp(p.sync?p.bpm:p.glitch.bpm,30.,320.);
        return {{anchor,breakStart,1,.15,false,-1,false,-1,-1,false,false,anchor>0.}};
    }
    if(!p.fill.enabled && !p.fill.accent && !scene.sunk) return scene.hits;
    std::vector<Hit> candidates;
    double clusterStart=-1.;
    for(const auto& hit:scene.hits) {
        if(hit.capture) { candidates.push_back(hit); if(hit.payoff>=0) break;clusterStart=-1.;continue; }
        if((!p.fill.enabled&&!p.fill.accent) || candidates.empty() || clusterStart<0 || hit.t-clusterStart>(p.fill.enabled?.032:.021)) {
            candidates.push_back(hit);clusterStart=hit.t;
        } else if(hit.impact>candidates.back().impact) candidates.back()=hit;
    }
    if(!p.fill.enabled) return candidates;
    anchor=p.fill.beats()*60./std::clamp(p.sync?p.bpm:p.glitch.bpm,30.,320.);
    const auto last=std::find_if(candidates.rbegin(),candidates.rend(),[](const Hit& h){return !h.capture && h.impact>.065;});
    const auto endIndex=candidates.back().payoff>=0?candidates.size()-1:last!=candidates.rend()?size_t(std::distance(last,candidates.rend())-1):candidates.size()-1;
    Hit landing=candidates[endIndex];
    candidates.erase(candidates.begin()+ptrdiff_t(endIndex));
    std::stable_sort(candidates.begin(),candidates.end(),[](const Hit& a,const Hit& b){
        return a.impact+(a.capture?.75:0.)>b.impact+(b.capture?.75:0.);});
    candidates.resize(std::min(candidates.size(),size_t(std::clamp(p.fill.density,2,16)-1)));
    std::stable_sort(candidates.begin(),candidates.end(),[](const Hit& a,const Hit& b){return a.t<b.t;});
    if(!candidates.empty()) {
        const double lo=candidates.front().t, span=std::max(.10,candidates.back().t-lo);
        const auto spacing=std::min(.011,anchor/(3.*double(candidates.size())));
        const auto window=std::max(0.,anchor*.79-spacing*double(candidates.size()));
        for(size_t i=0;i<candidates.size();++i) {
            auto& h=candidates[i];
            h.t=anchor*.035+spacing*double(i)+window*(h.t-lo)/span;
        }
    }
    landing.t=anchor;landing.anchor=true;landing.impact=std::max(landing.impact,.55);
    candidates.push_back(landing);
    applyGroove(candidates,anchor,p.play);
    return candidates;
}
inline Sample freezeImpact(const Sample& src,double rate) {
    Sample o;o.rate=rate;
    const auto count=size_t(.64*rate);
    o.left.assign(count,0.f);o.right.assign(count,0.f);
    if(src.left.size()<2) return o;
    const size_t grain=size_t(.055*rate), stride=std::max(size_t(1),size_t(.021*rate));
    const auto advance=src.rate/rate;
    for(size_t offset=0,g=0; offset<count;offset+=stride,++g) {
        const double begin=std::min(double(src.left.size()-1),src.rate*(.005+.005*(g%7)));
        for(size_t j=0;j<grain&&j+offset<count;++j) {
            const auto i=std::min(src.left.size()-1,size_t(begin+(g%2?grain-1-j:j)*advance));
            const double env=.64*std::pow(std::sin(pi*double(j)/grain),2.)*std::exp(-3.4*double(offset+j)/count);
            auto right=src.right.size()==src.left.size()?src.right[i]:src.left[i];
            const double pan=g%2?.76:.24;
            o.left[j+offset]+=float(env*src.left[i]*(1.-pan));
            o.right[j+offset]+=float(env*right*pan);
        }
    }
    return o;
}
inline void colorTail(Sample& sample,const PlaySettings& key,int material,double pitchRatio,bool feature) {
    if(!key.key&&!feature) return;
    constexpr double freqs[]{690.,274.,454.,520.,235.};
    const double fundamental=tunedHz(freqs[size_t(material)],key)/(key.key?pitchRatio:1.);
    const double decay=std::exp(-1./(.095*sample.rate));
    const auto filter=[&](std::vector<float>& chan,double hz) {
        const double phase=2*pi*hz/sample.rate, c=std::cos(phase), s=std::sin(phase);
        double x=0.,y=0.;
        for(auto& f:chan) {
            const double input=f, nx=decay*(c*x-s*y)+input*.004;
            y=decay*(s*x+c*y);x=nx;
            f=float((feature?.30:.49)*input+(feature?.83:.56)*std::tanh(y*6.3));
        }
    };
    filter(sample.left,fundamental);
    filter(sample.right,fundamental*2.);
}
enum FxShape : unsigned { HitPulse=1, HitStutter=2, HitReverse=4, HitCrush=8,
    HitRing=16, HitFM=32, HitAM=64, HitPocket=128, HitPrism=256, HitInward=512 };
struct VisualHit { double t; V p; unsigned shape; float strength; int material; double life=.26; };
struct BreakWave {
    std::array<float,96> peaks{};
    double seconds=0.;
};
inline BreakWave measureBreakWave(const std::vector<float>& left,const std::vector<float>& right,size_t start,double rate) {
    BreakWave wave;
    const auto frames=left.size()-std::min(start,left.size());
    wave.seconds=double(frames)/rate;
    for(size_t i=0;i<frames;++i) {
        auto& peak=wave.peaks[i*wave.peaks.size()/frames];
        const auto frame=start+i;
        peak=std::max(peak,std::max(std::abs(left[frame]),frame<right.size()?std::abs(right[frame]):0.f));
    }
    return wave;
}
struct Take { Scene scene; std::vector<VisualHit> visuals; double rate=48000, anchor=0; LaneSettings lane; double laneBpm=0; double breakAt=-1.,breakUntil=-1.; std::shared_ptr<const Scene> breakScene; std::vector<VisualHit> breakVisuals; size_t audibleHits=0, drumHits=0; std::vector<float> left,right; std::array<float,144> wave{}; BreakWave breakWave; };
inline Take renderSingle(Params p, const Bank& bank, const Custom& custom, double rate,const Scene* locked=nullptr,const Bank* synth=nullptr,const Bank* texture=nullptr) {
    Take out; out.rate=rate;out.lane=p.lane;
    if(p.lane.enabled) {
        out.laneBpm=std::clamp(p.sync?p.bpm:p.glitch.bpm,30.,320.);
        out.scene=traceLane(p.lane,out.laneBpm);
        p.fill={};p.play.call=false;p.rack.enabled=false;
        p.power=.72;p.pitch=p.volume=p.dark=0.;
    } else {
        out.scene=locked?*locked:p.rack.enabled?traceBreak(p):trace(p);
    }
    auto events=arrange(out.scene,p,out.anchor);
    if(events.empty()) return out;
    const bool moving=!out.scene.bodies.empty();
    std::array<Sample,maxBodies> lastVoice{};
    std::mt19937 rng(p.seed^0xa6897104u);
    const auto& fxBase=p.glitch;
    auto extra=std::max(fxBase.enabled()&&fxBase.stutter?(std::clamp(fxBase.repeats,2,8)-1)*fxBase.stepSeconds():0.,
      p.fill.accent?.13:0.);
    if(p.lane.enabled) for(const auto& h:events) {
        const auto fx=laneGlitch(p.lane,h.stepIndex,fxBase);
        if(fx.enabled() && fx.stutter) extra=std::max(extra,(std::clamp(fx.repeats,2,8)-1)*fx.stepSeconds());
    }
    const auto n=size_t(std::ceil((std::max(events.back().t,p.lane.enabled?out.scene.stop:0.)+2.0+extra)*rate));
    std::mt19937 gates(p.seed^0xdd7225aau), pairChoices(p.seed^0x7310e91u);
    std::mt19937 paletteRng(p.seed^0x19b81a4u);
    auto pick=[&](size_t m,std::mt19937& rng,Sample& storage,int overridePalette=followRackPalette)->const Sample* {
        const bool followsRack=overridePalette==followRackPalette;
        const auto choice=followsRack?rackSampleChoice(p.materialSlots[m],custom[m]):
                                      RackSampleChoice{RackSampleSource::factory};
        if(choice.source==RackSampleSource::imported) return custom[m].get();
        const auto palette=followsRack?p.palette:overridePalette;
        const auto blend=followsRack?p.paletteMix:defaultHybridMix;
        const auto chosen=p.lane.enabled?size_t(laneVariant(p.lane.tone,int(m))):size_t(rng()%factorySampleCount);
        if(choice.source==RackSampleSource::silent) {
            // Preserve the automatic draws so muting a slot does not reroll later hits.
            if(!p.lane.enabled && palette==3 && blend>0) (void) paletteRng();
            return nullptr;
        }
        const auto v=choice.variant>=0?size_t(choice.variant):chosen;
        const auto& first=factoryVoice(bank,synth,texture,m,v,palette);
        if(palette==3 && first && blend>0) {
            auto* layer=(p.lane.enabled?laneUsesSynthLayer(p.lane.tone,m):paletteRng()%100<64)?synth:texture;
            if(layer && (*layer)[m][v]) {
                storage=hybridVoice(*first,*(*layer)[m][v],blend);
                return &storage;
            }
        }
        return first.get();
    };
    size_t end=0,cutAt=0;
    double cutFade=.012;
    PitchedResampler pitched;
    for(size_t h=0;h<events.size();++h) {
        auto& hit=events[h];
        const auto stage=out.anchor>0?2.0*hit.t/out.anchor:moving?std::max(0.,(hit.t-events.front().t)*2.2):double(h);
        const double semitones=p.lane.enabled?hit.transpose:p.pitch*(1-std::exp(-stage*.48));
        const double pitchRatio=std::exp2(semitones/12.);
        if(p.fill.glass && out.anchor>0. && !hit.capture) {hit.material=0;if(hit.anchor)hit.other=-1;}
        const auto m=size_t(hit.material);
        Sample layeredA,layeredB;
        const auto overridePalette=p.lane.enabled && hit.stepIndex>=0?p.lane.paletteOverrides[size_t(hit.stepIndex)]:followRackPalette;
        const auto* chosen=pick(m,rng,layeredA,overridePalette);
        const auto* partner=moving && hit.other>=0?pick(size_t(hit.other),pairChoices,layeredB):nullptr;
        const auto playable=[](const Sample* sample) {return sample && sample->left.size()>1;};
        const bool primaryAudible=playable(chosen),partnerAudible=playable(partner);
        if(!primaryAudible && !partnerAudible) continue;
        if(out.left.empty()) {
            out.left.resize(n);
            out.right.resize(n);
        }
        ++out.audibleHits;
        const Sample* voice=primaryAudible?chosen:partner;
        const auto voiceMaterial=primaryAudible?hit.material:hit.other;
        Sample combined;
        if(primaryAudible && partnerAudible) {
            combined=excitePair(*chosen,*partner,rate,(hit.prism?2:hit.pair?p.rack.mode:0),hit.prism?.88:p.rack.depth,hit.material,hit.other,p.play,pitchRatio,&pitched);
            if(combined.left.size()>1) voice=&combined;
        }
        Sample frozen;
        if(hit.capture && hit.a>=0) {
            const auto& sample=lastVoice[size_t(hit.a)];
            if(hit.payoff!=0) {
                frozen=freezeImpact(sample.left.size()>1?sample:*voice,rate);
                colorTail(frozen,p.play,voiceMaterial,pitchRatio,hit.payoff==1);
                voice=&frozen;
            }
        } else if(out.scene.hasPocket) {
            auto remember=[&](int id) {
                if(id<0) return;
                auto& s=lastVoice[size_t(id)];
                const auto len=std::min(voice->left.size(),size_t(.125*voice->rate));
                s.rate=voice->rate;s.left.assign(voice->left.begin(),voice->left.begin()+ptrdiff_t(len));
                s.right.clear();
                if(voice->right.size()>=len) s.right.assign(voice->right.begin(),voice->right.begin()+ptrdiff_t(len));
            };
            remember(hit.a);remember(hit.b);
        }
        const auto& a=voice->left; const auto& b=voice->right;
        const double inc=pitchRatio*voice->rate/rate;
        const auto* pitchFilter=pitched.kernel(inc);
        const double d=1-std::exp(-stage*.4);
        const double cutoff=std::min(rate*.45,18000.*std::exp(-p.dark*d*4.0));
        const double alpha=1-std::exp(-2*pi*cutoff/rate);
        const bool accents=p.fill.accent || out.anchor>0;
        const double gain=(hit.anchor?1.42:1.)*(.15+.51*p.power)*std::pow(1-.41*p.volume,stage)*std::pow(hit.impact,moving?.65:.34)*(moving?.72:1.)*(p.lane.enabled?std::pow(10.,hit.gainDb/20.):1.);

        double pan=p.lane.enabled?(hit.pan+100)/200.:std::clamp(hit.p.x/width,.06,.94);
        if(p.fill.glass && out.anchor>0.) pan=hit.anchor?.5:.5+(pan-.5)*(.32+.68*(1.-hit.t/out.anchor));
        unsigned shape=HitPulse;
        if(hit.capture) shape|=HitPocket;
        if(hit.prism) shape|=HitPrism|HitRing;
        else if(hit.pair && p.rack.depth>0) {
            if(p.rack.mode==1) shape|=HitAM;
            if(p.rack.mode==2) shape|=HitRing;
            if(p.rack.mode==3) shape|=HitFM;
        }
        if((hit.anchor && p.fill.glass && !hit.capture) || hit.payoff==2) {
            const auto at=size_t(std::llround(hit.t*rate));
            const auto k=std::min(at,size_t(std::min(hit.payoff==2?.19:.10,
                hit.payoff==2?hit.t:out.anchor*.30)*rate));
            if(k>0) out.visuals.push_back({double(at-k)/rate,hit.p,HitReverse|HitInward,float(hit.impact),voiceMaterial,double(k)/rate});
            for(size_t j=0;j<k && j<at;++j) {
                const double source=std::min(double(a.size()-1),double(k-1-j)*inc);
                const auto mono=pitchFilter?pitched.read(a,b,source,pitchFilter).left:a[size_t(source)];
                const auto env=std::sin(pi*.5*double(j)/std::max(size_t(1),k));
                const float z=float((hit.payoff==2?.93:.42)*mono*env*std::min(1.,double(k-1-j)/18.));
                out.left[at-k+j]+=z*.80f;out.right[at-k+j]+=z*.80f;
            }
        }
        const float gl=float(gain*std::cos(pan*pi*.5)), gr=float(gain*std::sin(pan*pi*.5));
        const auto offset=size_t(std::llround(hit.t*rate));
        if(offset>=n) continue;
        if(hit.payoff==2) {
            out.visuals.push_back({hit.t,hit.p,shape,float(hit.impact),voiceMaterial});
            end=std::max(end,offset);cutAt=offset;cutFade=.003;continue;
        }
        if(hit.payoff==0) cutAt=offset+size_t(.019*rate);
        auto count=std::min({n-offset,size_t(2*rate),size_t(std::ceil((a.size()-1)/inc))});
        if((p.fill.enabled || p.fill.accent) && !hit.anchor && !hit.capture) {
            const double cap=hit.impact<.11?.055:hit.impact<.29?.13:.27;
            count=std::min(count,size_t(cap*rate));
        }
        if(hit.payoff==0) count=std::min(count,size_t(.017*rate));
        auto fx=p.lane.enabled?laneGlitch(p.lane,hit.stepIndex,fxBase):fxBase;
        if(p.fill.accent && !fxBase.enabled() && !hit.anchor && !hit.capture && hit.impact>=.11) {
            fx.chance=1.;fx.mix=hit.impact<.34?.33:.43;fx.step=3;fx.repeats=3;
            if(hit.impact<.34) fx.stutter=true; else {fx.reverse=true;fx.ring=true;fx.ringHz=210.;}
        }
        const auto countTaps=fx.stutter?std::clamp(fx.repeats,2,8):1;
        const auto interval=std::max(size_t(1),size_t(std::llround(fx.stepSeconds()*rate)));
        const double layer=!accents?1.:hit.impact<.11?0.:hit.impact<.29?.64:1.;
        const auto gate=[&]{
            if(!p.lane.enabled) return double(gates())/4294967296.;
            // A fixed per-step draw: adding a hit does not randomize other slots' FX.
            return double(laneHash(p.seed^(0x9e3779b9u*uint32_t(1+hit.stepIndex))))/4294967296.;
        };
        const bool effect = !hit.capture && !(p.fill.glass&&hit.anchor) && count>1 && fx.enabled() && gate() < fx.chance*layer;
        // A missed called pocket has a synthetic audio event with no physical hit.
        if(!p.fill.enabled && !p.fill.accent && h<out.scene.hits.size())
            out.scene.hits[h].glitched=effect;
        hit.glitched=effect;
        bool wetSlices=effect;
        if(effect && fx.reverse && fx.reverseLead) {
            const auto wanted=size_t(std::clamp(fx.stepSeconds()*1.2,.055,.16)*rate);
            const auto lead=std::min({offset,wanted,count});
            if(lead>11) {
                out.visuals.push_back({double(offset-lead)/rate,hit.p,HitReverse|HitInward,float(hit.impact),voiceMaterial,double(lead)/rate});
                for(size_t j=0;j<lead;++j) {
                    const double source=double(lead-1-j)*inc;
                    const auto [x,y]=pitched.read(a,b,std::min(source,double(a.size()-1)),pitchFilter);
                    const auto rise=std::pow(std::sin(pi*.5*double(j)/lead),2.);
                    const auto taper=std::min(1.,double(lead-1-j)/(rate*.0016));
                    const float g=float(rise*taper*fx.mix*.82);
                    out.left[offset-lead+j]+=x*gl*g;
                    out.right[offset-lead+j]+=y*gr*g;
                }
            }
            fx.reverse=false; // the lead is additive, not a reversed replacement for the landing transient
            wetSlices=fx.stutter||fx.crush||fx.ring;
        }
        if(wetSlices) {
            if(fx.stutter) shape|=HitStutter;
            if(fx.reverse) shape|=HitReverse;
            if(fx.crush) shape|=HitCrush;
            if(fx.ring) shape|=HitRing;
        }
        out.visuals.push_back({hit.t,hit.p,shape,float(hit.impact),voiceMaterial});
        const auto dry=wetSlices?float(1.-fx.mix):1.f;
        double l=0,r=0;
        for(size_t j=0;dry>0 && j<count;++j) {
            double pos=double(j)*inc; auto k=size_t(pos); if(k+1>=a.size()) break;
            const auto [x,y]=pitched.read(a,b,pos,pitchFilter);
            l+=alpha*(x-l); r+=alpha*(y-r);
            auto ramp=float(std::min({1.,double(j)/24.,double(count-1-j)/96.}));
            out.left[offset+j]+=float(l)*gl*ramp*dry; out.right[offset+j]+=float(r)*gr*ramp*dry;
        }
        if(dry>0) end=std::max(end,offset+count);
        if(!wetSlices || count<2) continue;
        const auto sliceLimit=fx.stutter?size_t(.72*double(interval)):fx.reverse?size_t(.22*rate):count;
        const auto slice=std::min(count,std::max(size_t(2),sliceLimit));
        const auto bits=std::clamp(14-int(std::lround(fx.crushAmount*11.)),3,14);
        const double levels=double(1<<(bits-1));
        const auto hold=std::max(size_t(1),size_t(std::llround(rate/(rate*.92*std::pow(.03125,fx.crushAmount)))));
        // Pitch-filter each repeated slice once; bitcrush and ring carrier still
        // run per repeat at their original rate/phase.
        std::vector<PitchedResampler::Stereo> repeated;
        if(pitchFilter && countTaps>1) repeated.reserve(slice);
        for(int tap=0;tap<countTaps;++tap) {
            const size_t to=offset+size_t(tap)*interval;
            if(to>=n) break;
            auto len=std::min(slice,n-to);
            if(out.anchor>0. && !hit.anchor) {
                const auto mark=size_t(std::llround(out.anchor*rate));
                if(to>=mark) break;
                len=std::min(len,mark-to);
            }
            double fl=0,fr=0,heldL=0,heldR=0;
            const double spread=p.lane.enabled?1.-std::abs(hit.pan)/100.:1.;
            const double tapPan=std::clamp(pan+(tap==0?0.:(tap%2?-.20:.20))*spread,
                                          p.lane.enabled?0.:.035,p.lane.enabled?1.:.965);
            const double tapGain=gain*fx.mix*(fx.stutter?1.09:1.)*std::pow(.84,tap);
            const double wl=tapGain*std::cos(tapPan*pi*.5), wr=tapGain*std::sin(tapPan*pi*.5);
            const auto fadeIn=std::max(4.,rate*.001), fadeOut=std::max(6.,rate*.003);
            const double phase=2*pi*std::min(rate*.225,fx.ringHz*(1.+.09*tap))/rate;
            for(size_t j=0;j<len;++j) {
                const double xPos=double(fx.reverse?slice-1-j:j)*inc;
                const auto sample=j<repeated.size()?repeated[j]:
                    pitched.read(a,b,std::min(xPos,double(a.size()-1)),pitchFilter);
                if(pitchFilter && countTaps>1 && j==repeated.size()) repeated.push_back(sample);
                const auto [x,y]=sample;
                fl+=alpha*(x-fl); fr+=alpha*(y-fr);
                double xfx=fl, yfx=fr;
                if(fx.crush) {
                    if(j%hold==0) {heldL=std::round(fl*levels)/levels;heldR=std::round(fr*levels)/levels;}
                    xfx=heldL;yfx=heldR;
                }
                const double mod=fx.ring?std::sin(phase*double(j)+.35*tap):1.;
                const auto envelope=std::min({1.,double(j)/fadeIn,double(len-1-j)/fadeOut});
                out.left[to+j]+=float(xfx*wl*envelope*mod);
                out.right[to+j]+=float(yfx*wr*envelope*mod);
            }
            end=std::max(end,to+len);
        }
    }
    if(cutAt>0) {
        end=std::min(end,cutAt);
        const auto fade=std::min(end,size_t(cutFade*rate));
        for(size_t j=0;j<fade;++j) {
            const float w=float(fade-1-j)/float(std::max(size_t(1),fade-1));
            out.left[end-fade+j]*=w;out.right[end-fade+j]*=w;
        }
    }
    // Keep the programmed scene, but don't manufacture a silent Take from empty slots.
    if(p.lane.enabled && out.audibleHits>0) end=std::max(end,size_t(std::llround(out.scene.stop*rate)));
    out.left.resize(end); out.right.resize(end);
    std::stable_sort(out.visuals.begin(),out.visuals.end(),[](auto& a,auto& b){return a.t<b.t;});
    for(size_t j=0;j<end;++j) {
        out.left[j]=std::tanh(out.left[j]*1.6f); out.right[j]=std::tanh(out.right[j]*1.6f);
        auto& bin=out.wave[std::min(out.wave.size()-1,j*out.wave.size()/end)];
        bin=std::max(bin,std::max(std::abs(out.left[j]),std::abs(out.right[j])));
    }
    return out;
}
inline float mixSaturated(float a,float b) {
    if(a==0.f) return b;
    if(b==0.f) return a;
    return float(std::clamp((double(a)+b)/std::max(1.e-9,1.+double(a)*b),-1.,1.));
}
inline double pocketPlaybackTime(const Take& take,double time) {
    return take.anchor>0. && take.scene.stop>0.?time*take.anchor/take.scene.stop:time;
}
inline void addRailPocketSounds(Take& take) {
    if(take.scene.lastRailPocketTime()<0.) return;
    const auto length=size_t(std::ceil(.075*take.rate));
    for(size_t i=0;i<take.scene.bodies.size();++i) {
        const auto slot=take.scene.pocketAt[i];
        if(slot<0) continue;
        const auto start=size_t(std::llround(pocketPlaybackTime(take,take.scene.gone[i])*take.rate));
        take.left.resize(std::max(take.left.size(),start+length));
        take.right.resize(take.left.size());
        const auto pan=.09+.82*pocketSlots[size_t(slot)].x/width;
        const auto left=float(std::cos(pan*pi*.5)), right=float(std::sin(pan*pi*.5));
        uint32_t noise=0xf92da921u^uint32_t(i*329+slot);
        double felt=0.;
        for(size_t n=0;n<length;++n) {
            const auto t=double(n)/take.rate;
            noise=noise*1664525u+1013904223u;
            const double white=double(noise>>8)/8388608.-1.;
            felt+=(white-felt)*.075;
            const auto envelope=std::min(t/.001,1.)*std::min(double(length-n)/(take.rate*.009),1.);
            const auto level=float((.33*felt*std::exp(-65.*t)+.043*white*std::exp(-340.*t))*envelope);
            take.left[start+n]=mixSaturated(take.left[start+n],level*left);
            take.right[start+n]=mixSaturated(take.right[start+n],level*right);
        }
        ++take.audibleHits;
    }
    take.wave.fill(0.f);
    for(size_t i=0;i<take.left.size();++i) {
        auto& bin=take.wave[std::min(take.wave.size()-1,i*take.wave.size()/take.left.size())];
        bin=std::max(bin,std::max(std::abs(take.left[i]),std::abs(take.right[i])));
    }
}

inline Scene traceRandomBreak(Params& tail,unsigned audibleMaterials) {
    tail.lane.enabled=false;tail.lane.handoff=0;
    tail.rack.enabled=true;tail.play.call=false;
    tail.fill.enabled=false;tail.fill.accent=false;tail.fill.glass=false;
    tail.seed^=0x8530e1a7u;
    std::mt19937 dice(tail.seed);
    tail.angle=double(int(dice()%1201)-600)*.012;
    tail.power=.88+double(dice()%121)*.001;
    tail.speed=std::max(1.38,tail.speed);
    tail.rack.friction=std::min(1.1,tail.rack.friction);
    auto scene=traceBreak(tail);
    if(scene.hits.empty()) {tail.angle=0;tail.power=1.;scene=traceBreak(tail);}
    if(audibleMaterials!=allLaneMaterials) {
        auto output=scene.hits.begin();
        for(auto hit:scene.hits) {
            const bool primary=audibleMaterials&(1u<<hit.material);
            const bool partner=hit.other>=0 && (audibleMaterials&(1u<<hit.other));
            if(!primary && !partner) continue;
            if(!primary) {hit.material=hit.other;std::swap(hit.a,hit.b);}
            if(!(primary && partner)) {hit.other=-1;hit.b=-1;hit.pair=false;}
            *output++=hit;
        }
        scene.hits.erase(output,scene.hits.end());
    }
    return scene;
}
struct RackBreak {
    Ref audio;
    std::shared_ptr<const Scene> scene;
    std::vector<VisualHit> visuals;
    std::vector<int> impactFrames;
    size_t audibleHits=0;
    Params recipe;
    unsigned materials=allLaneMaterials;
    BreakWave fullWave, impactWave;
    size_t impactStart() const {
        return impactFrames.empty()?0:std::min(audio->left.size(),size_t(impactFrames.front()));
    }
    void measureWaveforms() {
        fullWave=measureBreakWave(audio->left,audio->right,0,audio->rate);
        const auto first=impactStart();
        impactWave=first?measureBreakWave(audio->left,audio->right,first,audio->rate):fullWave;
    }
};
inline RackBreak renderRackBreak(Params p,const Bank& bank,const Custom& custom,double rate,const Bank* synth,
                                const Bank* texture,unsigned audibleMaterials) {
    auto tail=p;
    // Bypass belongs to the live lane. Avoid baking it into the stored Break source.
    tail.glitch.bypassed=false;
    const auto scene=traceRandomBreak(tail,audibleMaterials);
    auto shot=renderSingle(tail,bank,custom,rate,&scene,synth,texture);
    RackBreak rack;
    rack.recipe=p;rack.materials=audibleMaterials;
    rack.audio=std::make_shared<Sample>(Sample{shot.rate,std::move(shot.left),std::move(shot.right)});
    rack.audibleHits=shot.audibleHits;
    for(const auto& hit:shot.visuals) if(hit.shape&HitPulse)
        rack.impactFrames.push_back(int(std::llround(hit.t*rate)));
    rack.scene=std::make_shared<Scene>(std::move(shot.scene));
    rack.visuals=std::move(shot.visuals);
    rack.measureWaveforms();
    return rack;
}
struct BreakWindow {
    size_t start,end,loop;
};
inline BreakWindow breakWindow(const LaneSettings& lane,double bpm,double rate) {
    const auto step=lane.beatStep()*60./std::clamp(bpm,30.,320.);
    const auto start=size_t(std::llround(lane.gridIndex(lane.handoff-1)*step*rate));
    const auto loop=size_t(std::llround((lane.count()*step)*rate));
    const auto end=size_t(std::llround(lane.gridIndex(lane.breakLastStep())*step*rate))+(lane.breakWraps()?loop:0);
    return {start,end,loop};
}
struct BreakSlice {
    size_t start,end,frames,fadeIn,fadeOut;
    double increment;
};
inline BreakSlice breakSlice(const BreakPlayback& playback,const Sample& source,double rate,size_t trim,
                            std::optional<size_t> window) {
    const auto sourceFrames=source.left.size()-trim;
    const int in=std::clamp(playback.in,0,99), out=std::clamp(playback.out,in+1,100);
    const auto start=trim+sourceFrames*size_t(in)/100;
    const auto end=trim+(sourceFrames*size_t(out)+99)/100;
    const auto increment=(source.rate/rate)*(window?std::clamp(playback.speed,.25,4.):1.);
    const auto available=size_t(std::ceil(double(end-start)/increment));
    const auto frames=window?std::min(*window,available):available;
    const auto ramp=std::min(frames,size_t(std::llround(.003*rate)));
    const auto fadeIn=window&&(playback.reverse || in>0)?ramp:0;
    const auto fadeOut=window&&(frames==*window || out<100 || playback.reverse)?ramp:0;
    return {start,end,frames,fadeIn,fadeOut,increment};
}
class BreakSliceReader {
public:
    BreakSliceReader(const Sample& audio,const BreakSlice& plan,bool reverse,double gainDb,int stereoPan)
        :source(audio),slice(plan),reversed(reverse),level(float(std::pow(10.,std::clamp(gainDb,-36.,6.)/20.))),
         pan(std::clamp(stereoPan,-100,100)),cross(float(std::sin(std::abs(pan)*pi/200.))),
         farGain(std::sqrt(1.f-cross*cross)),nearScale(1.f/(1.f+cross)) {}
    std::pair<float,float> read(size_t i) const {
        const double travel=double(i)*slice.increment;
        const double position=reversed?std::max(double(slice.start),double(slice.end-1)-travel):
                                        std::min(double(slice.end-1),double(slice.start)+travel);
        const auto first=size_t(position);
        const auto next=std::min(first+1,slice.end-1);
        const auto fraction=position-double(first);
        const float rise=i<slice.fadeIn?float(i)/float(slice.fadeIn):1.f;
        const float fall=slice.frames-i<=slice.fadeOut?float(slice.frames-i-1)/float(slice.fadeOut):1.f;
        const auto gain=level*std::min(rise,fall);
        const auto read=[&](const auto& channel){return float(channel[first]+(channel[next]-channel[first])*fraction);};
        auto left=read(source.left),right=read(source.right.empty()?source.left:source.right);
        // Fold the opposite channel toward the pan target, retaining one-sided source material.
        if(pan<0) {left=(left+right*cross)*nearScale;right*=farGain;}
        if(pan>0) {right=(right+left*cross)*nearScale;left*=farGain;}
        return {std::clamp(left*gain,-1.f,1.f),std::clamp(right*gain,-1.f,1.f)};
    }
private:
    const Sample& source;
    const BreakSlice& slice;
    const bool reversed;
    const float level;
    const int pan;
    const float cross,farGain,nearScale;
};
template<class Output>
void renderBreakSlice(const LaneSettings& lane,const Sample& source,const BreakSlice& slice,Output&& output) {
    const BreakSliceReader reader(source,slice,lane.breakPlayback.reverse,lane.breakGainDb,lane.breakPan);
    for(size_t i=0;i<slice.frames;++i) {
        const auto [left,right]=reader.read(i);
        output(i,left,right);
    }
}
inline Sample renderBreakPreview(const LaneSettings& lane,double bpm,double rate,const Sample* take,const RackBreak* rack) {
    if(!lane.hasBreak() || (!take && !rack)) return {};
    const auto bounded=lane.breakEnd>0 || take || !lane.breakPlayback.isDefault();
    const auto window=breakWindow(lane,bpm,rate);
    const auto& source=take?*take:*rack->audio;
    const auto trim=bounded&&!take?rack->impactStart():size_t(0);
    const auto slice=breakSlice(lane.breakPlayback,source,rate,trim,
                                bounded?std::optional<size_t>(window.end-window.start):std::nullopt);
    Sample preview{rate,std::vector<float>(slice.frames),std::vector<float>(slice.frames)};
    renderBreakSlice(lane,source,slice,[&](size_t i,float left,float right){
        preview.left[i]=left;preview.right[i]=right;
    });
    return preview;
}
inline Take renderLaneAndRelay(Params p,const Bank& bank,const Custom& custom,double rate,const Scene* locked=nullptr,
                               const Bank* synth=nullptr,const Bank* texture=nullptr,unsigned audibleMaterials=allLaneMaterials,
                               const Sample* breakTake=nullptr,const RackBreak* cachedRack=nullptr) {
    if(!p.lane.enabled || !p.lane.hasBreak())
        return renderSingle(p,bank,custom,rate,locked,synth,texture);
    auto pattern=p;
    pattern.seed=0x51a7e244u;
    if(p.lane.breakMuted)
        return renderSingle(pattern,bank,custom,rate,nullptr,synth,texture);
    for(int i=0;i<p.lane.count();++i)
        if(p.lane.breakCovers(i)) pattern.lane.steps[size_t(i)]=0;
    auto out=renderSingle(pattern,bank,custom,rate,nullptr,synth,texture);
    const auto window=breakWindow(p.lane,out.laneBpm,rate);
    const auto offset=window.start;
    out.breakAt=double(offset)/rate;
    const auto& playback=p.lane.breakPlayback;
    const bool bounded=p.lane.breakEnd>0 || breakTake || !playback.isDefault();
    const bool wraps=p.lane.breakWraps();
    const auto gridFrames=window.loop;
    if(bounded) out.breakUntil=double(window.end)/rate;
    const auto generated=breakTake||cachedRack?RackBreak{}:renderRackBreak(p,bank,custom,rate,synth,texture,audibleMaterials);
    const auto& rack=cachedRack?*cachedRack:generated;
    const auto& source=breakTake?*breakTake:*rack.audio;
    // Bounded random shots start at their first impact. The full shot retains its cue travel.
    const auto trim=bounded&&!breakTake?rack.impactStart():size_t(0);
    if(!breakTake) out.breakWave=bounded?rack.impactWave:rack.fullWave;
    const auto slice=breakSlice(playback,source,rate,trim,
                                bounded?std::optional<size_t>(window.end-window.start):std::nullopt);
    const auto frames=slice.frames;
    if(!bounded) {
        out.breakScene=rack.scene;
        out.breakVisuals=rack.visuals;
        out.audibleHits+=rack.audibleHits;
    } else if(breakTake) {
        out.audibleHits+=frames>0;
    } else {
        const auto played=std::min(slice.end-slice.start,size_t(std::ceil(double(frames)*slice.increment)));
        const auto first=playback.reverse?slice.end-played:slice.start;
        out.audibleHits+=size_t(std::count_if(rack.impactFrames.begin(),rack.impactFrames.end(),
            [first,played](int frame){return size_t(frame)>=first && size_t(frame)<first+played;}));
    }
    out.lane=p.lane;
    if(frames==0) return out;
    const auto end=std::max(out.left.size(),wraps?gridFrames:offset+frames);
    out.left.resize(end);out.right.resize(end);
    renderBreakSlice(p.lane,source,slice,[&](size_t i,float left,float right){
        const auto target=wraps?(offset+i)%gridFrames:offset+i;
        out.left[target]=mixSaturated(out.left[target],left);
        out.right[target]=mixSaturated(out.right[target],right);
    });
    out.wave.fill(0.f);
    for(size_t i=0;i<end;++i) {
        auto& bin=out.wave[std::min(out.wave.size()-1,i*out.wave.size()/end)];
        bin=std::max(bin,std::max(std::abs(out.left[i]),std::abs(out.right[i])));
    }
    return out;
}

inline Take render(Params p,const Bank& bank,const Custom& custom,double rate,const Scene* locked=nullptr,const Bank* synth=nullptr,const Bank* texture=nullptr,const DrumSamples& drumSamples={},const Sample* breakTake=nullptr,const RackBreak* cachedRack=nullptr) {
    if(!p.lane.enabled) {
        auto out=renderLaneAndRelay(p,bank,custom,rate,locked,synth,texture);
        if(p.rack.railPockets && p.rack.pocketSound) addRailPocketSounds(out);
        return out;
    }
    const auto audible=laneAudibility(p.lane);
    auto musical=p;
    if(!audible.breakClip) musical.lane.handoff=0;
    for(auto& step:musical.lane.steps)
        if(step>0 && !(audible.materials&(1u<<((step-1)%types)))) step=0;
    auto out=renderLaneAndRelay(musical,bank,custom,rate,locked,synth,texture,allLaneMaterials,breakTake,cachedRack);
    out.lane=p.lane;
    if(audible.drums==0 || p.lane.drumLevel<=0.) return out;
    const double step=p.lane.beatStep()*60./std::clamp(p.sync?p.bpm:p.glitch.bpm,30.,320.);
    std::array<double,16> positions{};
    for(int i=0;i<16;++i) positions[size_t(i)]=p.lane.gridIndex(i)*step;
    auto masks=p.lane.drumMasks;
    for(size_t row=0;row<masks.size();++row) if(!(audible.drums&(1u<<row))) masks[row]=0;
    auto drum=renderDrums(masks,p.lane.drumKit,p.lane.count(),positions,rate,drumSamples);
    if(!drum.hits || drum.left.empty()) return out;
    out.drumHits=drum.hits;out.audibleHits+=drum.hits;
    const size_t end=std::max({out.left.size(),drum.left.size(),size_t(std::ceil(p.lane.count()*step*rate))});
    out.left.resize(end);out.right.resize(end);
    auto mix=[](float dry,float drums){
        if(drums==0.f) return dry;
        const double a=std::tanh(drums);
        return float(std::clamp((dry+a)/std::max(1.e-9,1.+dry*a),-1.,1.));
    };
    const auto gain=float(std::clamp(p.lane.drumLevel,0.,1.));
    for(size_t i=0;i<drum.left.size();++i) {
        out.left[i]=mix(out.left[i],drum.left[i]*gain);
        out.right[i]=mix(out.right[i],drum.right[i]*gain);
    }
    out.wave.fill(0.f);
    for(size_t i=0;i<end;++i) {
        auto& bin=out.wave[std::min(out.wave.size()-1,i*out.wave.size()/end)];
        bin=std::max(bin,std::max(std::abs(out.left[i]),std::abs(out.right[i])));
    }
    return out;
}

}
