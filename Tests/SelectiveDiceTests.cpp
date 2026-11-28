#include "../Source/SelectiveDice.h"
#include <cstdlib>
#include <iostream>
#include <tuple>

using namespace rb;
static void check(bool ok, const char* message) {
    if(!ok) { std::cerr << message << '\n'; std::exit(1); }
}
using Payload=std::tuple<int,int,double,int,int,LaneRhythm>;
static Payload slot(const LaneSettings& lane,int i) {
    return {lane.steps[size_t(i)],lane.semitones[size_t(i)],lane.gainDb[size_t(i)],lane.pan[size_t(i)],
            lane.paletteOverrides[size_t(i)],lane.rhythms[size_t(i)]};
}
static std::vector<Payload> unlockedHits(const LaneSettings& lane,uint16_t locks) {
    std::vector<Payload> hits;
    for(int i=0;i<lane.count();++i)
        if(!(locks&(1u<<i)) && lane.steps[size_t(i)]>0) hits.push_back(slot(lane,i));
    return hits;
}
int main() {
    for(int length:{8,16}) for(int face=1;face<=6;++face) for(int mode=0;mode<3;++mode) {
        LaneSettings a;
        a.length=length;a.tone=23532;a.swing=63.;
        for(int i=0;i<16;++i) {
            a.steps[size_t(i)]=i%3==0?0:1+(i%(2*types));
            a.semitones[size_t(i)]=i-8;a.gainDb[size_t(i)]=-.5*i;
            a.pan[size_t(i)]=3*i-20;
            a.paletteOverrides[size_t(i)]=a.steps[size_t(i)]>0?i%5-1:followRackPalette;
            a.rhythms[size_t(i)]=a.steps[size_t(i)]>0?LaneRhythm(i%3):LaneRhythm::single;
        }
        for(uint16_t locks:{0,1,2,3,0x55aa,0x7fff,0xffff}) for(uint32_t seed=1;seed<100;++seed) {
            const auto b=selectiveRollLane(a,seed,face,locks,mode);
            const auto deterministic=selectiveRollLane(a,seed,face,locks,mode);
            check(b.tone==a.tone && b.length==a.length && b.swing==a.swing && b.division==a.division,"global settings changed");
            check(b.steps==deterministic.steps && b.gainDb==deterministic.gainDb &&
                  b.semitones==deterministic.semitones && b.pan==deterministic.pan &&
                  b.paletteOverrides==deterministic.paletteOverrides && b.rhythms==deterministic.rhythms,"not deterministic");
            bool occupancyChanged=false;
            int open=0;
            for(int i=0;i<16;++i) {
                if(i>=a.count() || (locks&(1u<<i))) {
                    check(slot(a,i)==slot(b,i),"locked or hidden step changed");
                    continue;
                }
                ++open;
                const auto old=a.steps[size_t(i)], value=b.steps[size_t(i)];
                occupancyChanged|=(old>0)!=(value>0);
                if(mode==1) {
                    check((old==0)==(value==0) && (old>types)==(value>types),"material roll changed occupancy or accent");
                    check(a.gainDb[size_t(i)]==b.gainDb[size_t(i)] && a.semitones[size_t(i)]==b.semitones[size_t(i)],"material roll changed gain or pitch");
                    check(a.pan[size_t(i)]==b.pan[size_t(i)],"material roll changed pan");
                    check(a.paletteOverrides[size_t(i)]==b.paletteOverrides[size_t(i)],"material roll changed sound bank");
                    check(a.rhythms[size_t(i)]==b.rhythms[size_t(i)],"material roll changed per-ball rhythm");
                    if(old>0) check(old!=value,"material was not rerolled");
                }
            }
            if(mode==2) {
                const auto payload=unlockedHits(a,locks);
                check(payload==unlockedHits(b,locks),"rhythm roll separated payload or changed order");
                if(!payload.empty() && int(payload.size())<open) check(occupancyChanged,"rhythm roll did not change occupancy");
            }
            if(mode==0) check(std::any_of(b.steps.begin(),b.steps.begin()+b.count(),[](int x){return x>0;}),"Both roll silenced a playable lane");
        }
    }
    LaneSettings empty;empty.steps.fill(0);empty.length=8;
    const auto rolled=selectiveRollLane(empty,1,4,0x007f,0);
    check(rolled.steps[7]>0 && unlockedHits(rolled,0).size()==1,"reroll should use the only unlocked empty slot");
    check(selectiveRollLane(empty,1,4,0xffff,0).steps==empty.steps,"all locked silence must stay silent");
    empty.steps[7]=3;empty.steps[15]=5;
    empty.semitones[7]=8;empty.gainDb[7]=-4.;empty.pan[7]=-55;empty.paletteOverrides[7]=2;
    empty.rhythms[7]=LaneRhythm::dotted;
    empty.fxMask[7]=LaneReverse;empty.fxMix[7]=45;empty.fxReverse[7]=1;
    empty.handoff=7;empty.breakEnd=8;empty.drumMasks[0]=0x9181;
    const auto shifted=rotateLane(empty,1);
    check(slot(shifted,0)==slot(empty,7) && slot(shifted,15)==slot(empty,15) &&
          shifted.fxMask[0]==LaneReverse && shifted.fxMix[0]==45 && shifted.fxReverse[0]==1 &&
          shifted.handoff==8 && shifted.breakLastStep()==1 && shifted.breakWraps() &&
          shifted.drumMasks==empty.drumMasks && rotateLaneMask(0x8080,8,1)==0x8001,
          "Rotating 8 steps must wrap the visible payload, FX, Break and locks while retaining hidden steps and drums");
    const auto restored=rotateLane(shifted,-1);
    check(restored.steps==empty.steps && restored.rhythms==empty.rhythms && restored.fxMask==empty.fxMask && restored.drumMasks==empty.drumMasks &&
          restored.handoff==empty.handoff && restored.breakEnd==empty.breakEnd,"The opposite shift must restore the pattern");
    std::cout << "Selective dice tests passed\n";
}
