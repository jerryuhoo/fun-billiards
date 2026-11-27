#pragma once
#include "Engine.h"

namespace rb {
constexpr int clubBallCount=6;
struct ClubRound {
    std::vector<Body> balls;
    int score=0, streak=0, bestStreak=0, shots=0, potted=0;
    bool won=false;
};
inline ClubRound newClubRound() {
    ClubRound r;
    r.balls=setupBreak(clubBallCount);
    for(size_t i=1;i<r.balls.size();++i) r.balls[i].label=int(i);
    return r;
}
struct ClubMark {double t;int slot,points,score,combo,count; bool scratch=false;};
struct ClubResult {
    ClubRound next;
    std::vector<ClubMark> marks;
    double winTime=-1;
};
inline V safeCueSpot(const std::vector<Body>& live) {
    auto available=[&](V q) {
        for(size_t i=1;i<live.size();++i)
            if((live[i].p-q).len()<live[i].radius+live[0].radius+.006) return false;
        return true;
    };
    if(available(breakStart)) return breakStart;
    for(int x=2;x<=13;++x) for(int y=2;y<=8;++y) {
        const V q{x*.10,y*.10};
        if(available(q)) return q;
    }
    return breakStart;
}
inline ClubResult settleClubShot(const ClubRound& before,const Scene& scene) {
    ClubResult out; auto& r=out.next;r=before;
    if(before.won || scene.bodies.empty() || scene.frames.empty()) return out;
    ++r.shots;
    std::vector<size_t> sunk;
    for(size_t i=0;i<scene.bodies.size();++i) if(scene.pocketAt[i]>=0) sunk.push_back(i);
    std::stable_sort(sunk.begin(),sunk.end(),[&](size_t a,size_t b){return scene.gone[a]<scene.gone[b];});
    bool scratch=false,potted=false;
    for(auto i:sunk) {
        const int old=r.score;
        if(i==0) {
            scratch=true;r.score=std::max(0,r.score-50);r.streak=0;
        } else {
            potted=true;++r.potted;++r.streak;
            r.bestStreak=std::max(r.bestStreak,r.streak);
            r.score+=100+50*(r.streak-1);
            if(r.potted==clubBallCount) {r.won=true;out.winTime=scene.gone[i]+.12;}
        }
        out.marks.push_back({scene.gone[i],scene.pocketAt[i],r.score-old,r.score,r.streak,r.potted,i==0});
    }
    if(!potted || scratch) r.streak=0;
    r.balls.clear();
    for(size_t i=0;i<scene.bodies.size();++i) {
        if(i>0 && scene.pocketAt[i]>=0) continue;
        auto b=scene.bodies[i];b.p=scene.frames.back().positions[i];b.v={};
        r.balls.push_back(b);
    }
    if(scratch) r.balls[0].p=safeCueSpot(r.balls);
    return out;
}
inline Params clubShotParams(double angle,double power,uint32_t seed) {
    Params p;p.sync=false;p.rack.enabled=true;p.palette=0;
    p.angle=angle;p.power=std::clamp(power,.04,1.);p.seed=seed;
    p.speed=1.08;p.rack.friction=1.45;p.elasticity=.80;
    p.pitch=0.;p.volume=.31;p.dark=.26;
    return p;
}
inline double clubPotPitch(int combo) {
    constexpr double notes[]{523.251,587.330,659.255,783.991,880.000,1046.502};
    return notes[std::clamp(combo-1,0,5)]; // C5 D5 E5 G5 A5 C6, matching the victory chord
}
inline void addClubPotSounds(Take& out,const std::vector<ClubMark>& marks) {
    const auto sr=out.rate;
    if(marks.empty() || !std::isfinite(sr) || sr<=0.) return;
    for(const auto& mark:marks) {
        if(mark.slot<0 || mark.slot>=int(pocketSlots.size()) || !std::isfinite(mark.t) || mark.t<0.) continue;
        const bool scratch=mark.scratch;
        const auto start=size_t(std::llround(mark.t*sr));
        const auto length=size_t(std::ceil((scratch?.19:.158)*sr));
        out.left.resize(std::max(out.left.size(),start+length));
        out.right.resize(std::max(out.right.size(),out.left.size()));
        const double pan=.18+.64*pocketSlots[size_t(mark.slot)].x/width;
        const float l=float(std::cos(pan*pi*.5)), r=float(std::sin(pan*pi*.5));
        const double freq=clubPotPitch(mark.combo);
        uint32_t random=0xd192ed03u ^ uint32_t(start) ^ uint32_t(mark.slot);
        double low=0.;
        for(size_t n=0;n<length;++n) {
            const double t=double(n)/sr;
            random=1664525u*random+1013904223u;
            const double grain=double(random>>8)/8388608.-1.;
            low+=(grain-low)*.22;
            const double attack=std::min(1.,t/.0018), release=std::min(1.,double(length-n)/(sr*.014));
            const double thud=.18*std::sin(2*pi*(114.*t+13.5*(1.-std::exp(-26.*t))/26.))*std::exp(-37.*t)
                              +.10*low*std::exp(-130.*t);
            const double phase=2*pi*freq*t;
            const double bell=(std::sin(phase+.47*std::sin(2.08*phase)*std::exp(-48.*t))+
                                .18*std::sin(2.76*phase))*.208*std::exp(-30.*t);
            const double drop=.18*std::sin(2*pi*(116.*t+73.*(1.-std::exp(-22.*t))/22.))*std::exp(-19.*t);
            const float x=float((scratch?.72*thud+drop:thud+bell)*attack*release);
            const auto j=start+n;
            out.left[j]=std::clamp(out.left[j]+x*l,-1.f,1.f);
            out.right[j]=std::clamp(out.right[j]+x*r,-1.f,1.f);
        }
    }
}
inline void addClubVictory(Take& out,double when) {
    if(when<0.) return;
    const auto sr=out.rate;
    constexpr double notes[]{523.251,659.255,783.991,1046.502,1318.510};
    const auto total=size_t(std::ceil((when+.94)*sr));
    out.left.resize(std::max(total,out.left.size()));out.right.resize(out.left.size());
    for(size_t k=0;k<5;++k) {
        const auto start=size_t(std::llround((when+k*.088)*sr));
        const auto len=std::min(out.left.size()-start,size_t(.55*sr));
        const double pan=.32+.09*k;
        for(size_t n=0;n<len;++n) {
            const double t=double(n)/sr,w=2*pi*notes[k]*t;
            const double e=std::min(1.,t/.006)*std::exp(-8.*t)*std::min(1.,double(len-n)/(.013*sr));
            const double x=(std::sin(w+.41*std::sin(2.26*w)*std::exp(-22*t))+.24*std::sin(2*w))*.125*e;
            out.left[start+n]=float(std::tanh(out.left[start+n]+x*std::cos(pan*pi*.5)));
            out.right[start+n]=float(std::tanh(out.right[start+n]+x*std::sin(pan*pi*.5)));
        }
    }
}
}
