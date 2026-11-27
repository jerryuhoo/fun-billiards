#pragma once
#include "Engine.h"

namespace rb {

// Bits 0–15 represent slots, including rests. Modes are Both, Material, and Rhythm.
inline LaneSettings selectiveRollLane(LaneSettings current, uint32_t seed, int face,
                                      uint16_t locks, int mode) {
    auto result = current;
    std::mt19937 dice(seed ^ 0xac5eb953u);
    std::array<int,16> open{}, from{}, target{};
    int openCount=0, sourceCount=0;
    for(int i=0;i<current.count();++i) {
        if((locks & (uint16_t(1) << i))!=0) continue;
        open[size_t(openCount++)]=i;
        if(current.steps[size_t(i)]>0) from[size_t(sourceCount++)]=i;
    }
    if(openCount==0) return result;

    const auto changeMaterial=[&](int old) {
        const int previous=(old-1)%types;
        auto next=int(dice()%(types-1));
        if(next>=previous) ++next;
        return (old>types?types:0)+next+1;
    };

    if(mode==1) {
        for(int i=0;i<sourceCount;++i) {
            const auto at=size_t(from[size_t(i)]);
            result.steps[at]=changeMaterial(current.steps[at]);
        }
        return result;
    }

    const auto proposal=rollLane(current,seed,face);

    if(mode==2) {
        if(sourceCount==0 || sourceCount==openCount) return result;
        int placed=0;
        for(int i=0;i<openCount && placed<sourceCount;++i) {
            const auto at=open[size_t(i)];
            if(proposal.steps[size_t(at)]>0) target[size_t(placed++)]=at;
        }
        // Refill any missing hits at open steps, even when the dice's preferred beats are locked.
        const int start=int(dice()%uint32_t(openCount));
        for(int i=0;i<openCount && placed<sourceCount;++i) {
            const auto at=open[size_t((start+i)%openCount)];
            if(std::find(target.begin(),target.begin()+placed,at)==target.begin()+placed)
                target[size_t(placed++)]=at;
        }
        std::sort(target.begin(),target.begin()+sourceCount);
        if(std::equal(target.begin(),target.begin()+sourceCount,from.begin())) {
            int replacement=-1;
            for(int i=0;i<openCount;++i) {
                const auto at=open[size_t((start+i)%openCount)];
                if(current.steps[size_t(at)]==0) {replacement=at;break;}
            }
            target[size_t(dice()%uint32_t(sourceCount))]=replacement;
            std::sort(target.begin(),target.begin()+sourceCount);
        }
        for(int i=0;i<sourceCount;++i) {
            const auto at=size_t(from[size_t(i)]);
            result.steps[at]=0;result.semitones[at]=0;result.gainDb[at]=0.;result.pan[at]=0;
            result.paletteOverrides[at]=followRackPalette;
        }
        // Keep the audible payload (including legacy accents) and its order intact.
        for(int i=0;i<sourceCount;++i) {
            const auto old=size_t(from[size_t(i)]), at=size_t(target[size_t(i)]);
            result.steps[at]=current.steps[old];
            result.semitones[at]=current.semitones[old];
            result.gainDb[at]=current.gainDb[old];
            result.pan[at]=current.pan[old];
            result.paletteOverrides[at]=current.paletteOverrides[old];
        }
        return result;
    }

    const auto clear=[&](size_t at) {
        result.steps[at]=0;result.semitones[at]=0;result.gainDb[at]=0.;result.pan[at]=0;
        result.paletteOverrides[at]=followRackPalette;
    };
    const auto place=[&](size_t at,int material) {
        if(current.steps[at]==0) {
            result.semitones[at]=0;result.gainDb[at]=0.;result.pan[at]=0;
            result.paletteOverrides[at]=followRackPalette;
        }
        result.steps[at]=material;
    };
    bool rhythmChanged=false;
    for(int i=0;i<openCount;++i) {
        const auto at=size_t(open[size_t(i)]);
        const int suggested=proposal.steps[at], old=current.steps[at];
        rhythmChanged|=(suggested>0)!=(old>0);
        if(suggested==0) clear(at);
        else if(old>0 && (suggested-1)%types==(old-1)%types) place(at,changeMaterial(suggested));
        else place(at,suggested);
    }
    const bool anyHit=std::any_of(result.steps.begin(),result.steps.begin()+current.count(),[](int x){return x>0;});
    if(!anyHit) {
        // Never turn a Both roll into a silent lane; an open step can always hold a hit.
        const auto at=size_t(open[size_t(dice()%uint32_t(openCount))]);
        const int old=current.steps[at];
        place(at,old>0?changeMaterial(old):1+int(dice()%types));
    } else if(!rhythmChanged) {
        const int start=int(dice()%uint32_t(openCount));
        for(int i=0;i<openCount;++i) {
            const auto at=size_t(open[size_t((start+i)%openCount)]);
            if(result.steps[at]==0) {
                place(at,1+int(dice()%types));
                return result;
            }
        }
        // The only open slot may already have the lane's only hit.
        if(std::count_if(result.steps.begin(),result.steps.begin()+current.count(),[](int x){return x>0;})>1)
            clear(size_t(open[size_t(start)]));
    }
    return result;
}
}
