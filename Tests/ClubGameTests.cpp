#include "../Source/ClubGame.h"
#include <cstdlib>
#include <iostream>
void check(bool value,const char* what) {if(!value){std::cerr<<what<<'\n';std::exit(1);}}
int main() {
    auto round=rb::newClubRound();
    check(round.balls.size()==7 && !round.score,"A new round must have six object balls and a cue");
    const double angles[]{143.75,83.75,2.5};
    const double forces[]{1.,1.,.63};
    const int points[]{250,1000,1350};
    const int counts[]{2,5,6};
    for(int i=0;i<3;++i) {
        auto scene=rb::traceBreak(rb::clubShotParams(angles[i],forces[i],1),&round.balls);
        auto outcome=rb::settleClubShot(round,scene);
        check(outcome.next.score==points[i] && outcome.next.potted==counts[i] &&
              outcome.next.balls.size()==size_t(7-counts[i]),"Actual three-shot rack score mismatch");
        check((outcome.winTime>=0)==(i==2),"Only the final shot should complete a round");
        round=std::move(outcome.next);
    }
    check(round.won && round.bestStreak==6 && round.shots==3,"Wrong final tallies");

    for(int hole=0;hole<6;++hole) {
        auto scratch=rb::newClubRound();scratch.balls.resize(1);scratch.score=85;scratch.streak=2;
        scratch.balls[0].p={.32,.49};
        const auto v=rb::pocketSlots[size_t(hole)]-scratch.balls[0].p;
        auto p=rb::clubShotParams(std::atan2(v.y,v.x)*180./rb::pi,1.,2);
        auto s=rb::traceBreak(p,&scratch.balls);
        auto next=rb::settleClubShot(scratch,s);
        check(s.pocketAt[0]==hole && next.marks.size()==1 && next.marks[0].scratch &&
            next.next.streak==0 && next.next.score==35 && next.next.potted==0 &&
            (next.next.balls[0].p-rb::breakStart).len()<1.e-8,"Scratch or six-pocket routing incorrect");
    }
    auto miss=rb::newClubRound();miss.streak=3;miss.score=250;
    const auto s=rb::traceBreak(rb::clubShotParams(180.,.10,3),&miss.balls);
    auto next=rb::settleClubShot(miss,s);
    check(next.next.streak==0 && next.next.score==250 && next.next.potted==0,"Missing must reset streak only");

    rb::Take tune;tune.rate=48000;
    rb::addClubVictory(tune,.25);
    check(tune.left.size()==tune.right.size() && tune.left.size()>48000 &&
        std::all_of(tune.left.begin(),tune.left.begin()+12000,[](float x){return x==0.f;}) &&
        std::any_of(tune.left.begin()+12000,tune.left.end(),[](float x){return std::abs(x)>.02f;}) &&
        tune.left!=tune.right,"Victory chime missing or not stereo");
    rb::Take feedback;feedback.rate=48000;
    feedback.left.assign(24000,.014f);feedback.right=feedback.left;
    const auto clean=feedback.left;
    rb::addClubPotSounds(feedback,{{.12,0,100,100,1,1,false},{.26,5,150,250,2,2,false}});
    check(std::equal(feedback.left.begin(),feedback.left.begin()+5760,clean.begin()),
        "Pocket feedback altered earlier collisions");
    auto power=[](const auto& a,size_t from,size_t count){
        double e=0.;for(size_t i=from;i<from+count;++i) e+=(a[i]-.014f)*(a[i]-.014f);return e;
    };
    check(power(feedback.left,5780,2100)>2*power(feedback.right,5780,2100) &&
          power(feedback.right,12500,2000)>power(feedback.left,12500,2000),
          "Pocket feedback did not move between the left and right pockets");
    for(int i=1;i<=5;++i) check(rb::clubPotPitch(i)<rb::clubPotPitch(i+1),"Combo pitch did not rise");
    rb::Take scratchSound;scratchSound.rate=48000;
    rb::addClubPotSounds(scratchSound,{{.12,0,-50,50,0,0,true}});
    check(scratchSound.left.size()>10000 && scratchSound.left[5880]!=feedback.left[5880],"Scratch does not have a distinct sound");
    std::cout<<"PASS: physical cleared rack, six pockets, combos, scratch, cue respawn, miss, victory timing\n";
}
