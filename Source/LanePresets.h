#pragma once
#include "Engine.h"

namespace rb {
inline constexpr const char* initPresetName="Init Preset";
inline constexpr const char* factoryLaneNames[]{
    "Pocket Dust","Glass Pickup","Rust Ratchet","Neon Replies","Rubber Swing","After Hours Relay",
    "Pearl Skips","Mahogany Answer","Soda Pop","Mercury Stairs","Glass Rewind","Porcelain Tripwire",
    "Velvet Ratchet","Orbital Replies","Iron Hiccup","Ice Chips","Circuit Kiss","Felt Whoosh",
    "Late Checkout","Tinfoil Shuffle","Marble Spill","Crystal Morse","Basement Whispers","Soft Jolt",
    "Signal Bloom","Split Prism","Microbreak Cut","Orbit Handoff","Offbeat Lanterns","Last Ball Reverse",
    "Tape Kitchen","Porch Swing","Dust Break","Needle Drop","Backseat Bounce","Crate Ghosts",
    "Warm Two-Step","Half-Lit Room","808 Evening","Triplet Mirage","Subway Skid","Glass Trap",
    "Neon Garage","Acid Alley","Zero-G Tom","Afterimage Club","Steel Four","Snap Backbeat",
    "Pocket Breakbeat","Tight 2-Step","Laser Disco","Warehouse Stomp","Ghosted 16ths","One More Rack"
};
inline constexpr size_t factoryClassicCount=6, factoryBeatStart=30, factoryBeatCount=24;
static_assert(sizeof(factoryLaneNames)/sizeof(*factoryLaneNames)==factoryBeatStart+factoryBeatCount);

struct FactoryLane {
    LaneSettings lane;
    int palette=0;
    Glitch fx;
    bool drums=false;
    int kit=0;
    std::array<uint16_t,4> drumMasks{};
    bool laneMute=false;
};
namespace lane_presets_detail {
struct Hit {
    int step=0, material=0, pitch=0;
    double gain=0;
    int fx=0, mix=-1, rev=-1, pan=0;
};
struct Fill {
    int length, division, swing, palette, handoff, repeats, repeatStep;
    double ringHz, crush;
    Hit hits[5];
    int breakEnd=0;
};
inline constexpr int S=LaneStutter, R=LaneReverse, C=LaneCrush, M=LaneRing;
inline constexpr Fill fills[]{
    {16,1,53,3,0,2,3, 440,.38, {{3,1,0,-7,0,-1,-1,-14},{7,1,7,-8},{11,4,12,-6,M,28,-1,22},{15,1,7,-4,S,34}}},
    {16,1,62,0,0,2,3, 160,.45, {{4,2,-5,-7,0,-1,-1,-16},{8,2,0,-4},{10,4,3,-10,0,-1,-1,24},{16,2,7,-5,S,25}}},
    {8,1,52,2,0,2,4, 320,.52, {{2,5,0,-5},{5,5,5,-7},{7,1,12,-4,C,36},{8,5,7,-4}}},
    {16,1,50,1,0,3,3, 196,.64, {{5,3,-7,-6},{9,3,0,-6,M,38},{13,3,3,-5},{16,3,7,-4,C,54}}},
    {16,1,50,3,0,2,3, 330,.44, {{4,1,-2,-7,R,65,1,-20},{8,1,0,-5},{13,1,5,-8,R,55,1,20},{16,1,12,-3,R,72,0}}},
    {8,2,55,0,0,2,4, 392,.40, {{2,4,0,-6},{4,4,7,-5},{5,4,9,-8,M,33},{7,1,12,-5,S,32}}},
    {16,1,66,2,0,3,4, 220,.42, {{2,5,-5,-8},{7,2,0,-6},{12,5,0,-5,S,43},{15,5,5,-3,S,50}}},
    {16,1,56,1,0,2,2, 261.63,.35, {{4,1,7,-8,M,40,-1,-22},{9,4,0,-7},{12,4,7,-8,M,35,-1,24},{16,1,12,-5,R|M,52,0}}},
    {8,2,50,1,0,2,4, 146.83,.77, {{3,3,-12,-5,C,52},{5,3,-5,-7},{6,2,0,-8},{8,3,0,-3,S|C,58}}},
    {16,1,51,3,0,2,4, 587.33,.32, {{3,1,7,-10},{7,1,12,-7},{10,4,5,-8},{11,1,14,-11},{15,1,19,-5,S,23}}},
    {16,1,54,1,0,2,4, 523.25,.56, {{4,4,7,-7,M,41},{7,5,0,-6},{12,1,12,-5,R,50,1},{15,4,14,-6,C,48}}},
    {8,0,68,0,0,2,3, 185,.33, {{2,2,-7,-8},{5,5,-2,-8},{7,2,0,-5,R,64,1},{8,5,5,-8}}},
    {16,1,60,3,0,2,3, 293.66,.42, {{7,2,0,-8},{12,4,-5,-7},{14,1,5,-5,R,52,1},{16,1,12,-3,S,29}}},
    {16,1,64,1,0,2,4, 311.13,.66, {{2,3,7,-9,C,35},{6,3,0,-6},{8,2,0,-9},{12,3,5,-5,M,24},{16,3,12,-6}}},
    {16,2,53,0,0,3,4, 244,.46, {{3,2,0,-7},{8,4,7,-6},{11,4,5,-9},{13,4,3,-8},{14,2,0,-5,S,37}}},
    {8,0,50,3,0,3,3, 659.25,.40, {{1,1,0,-8},{3,1,12,-6,S,30},{6,1,7,-8},{8,1,19,-4,M,31}}},
    {16,0,59,2,0,2,3, 123.47,.33, {{4,5,-12,-7},{9,2,-7,-8},{14,4,0,-9,M,26},{16,2,0,-6,R,52,1}}},
    {8,2,58,2,0,3,4, 246.94,.55, {{2,5,0,-7},{4,5,3,-6},{7,5,7,-4,S,35},{8,4,12,-7}}},
    {16,1,56,3,0,2,3, 440,.34, {{4,4,-5,-9,M,28},{8,1,0,-8},{13,1,7,-5,R,48,1},{15,4,12,-5,M,40}}},
    {16,1,50,3,0,3,4, 349.23,.48, {{3,1,0,-7},{6,4,-5,-9,M,24},{10,1,7,-5},{13,4,0,-9,R,42,1},{15,1,12,-4,S,39}}},
    {16,1,55,1,0,4,4, 207.65,.74, {{5,3,0,-8},{10,5,-7,-6,C,36},{13,3,3,-6},{15,3,7,-5,S|C,48},{16,1,12,-7}}},
    {16,1,57,2,10,2,3, 261.63,.42, {{2,5,0,-8},{5,2,-5,-5},{7,4,7,-5,M,30},{9,1,12,-4,R,61,0},{15,1,7,-6,S,31,-1,18}},13},
    {16,1,63,0,0,2,3, 329.63,.39, {{3,2,0,-6},{7,4,7,-5},{11,2,3,-8},{15,4,12,-4,M,39}}},
    {8,1,50,3,0,3,4, 440,.41, {{4,2,-5,-7},{6,1,0,-8,R,52,1},{8,1,12,-2,R|S,67,0}}},
};
static_assert(sizeof(fills)/sizeof(*fills)==factoryBeatStart-factoryClassicCount);

// Human-readable 16-step grids. Position 1 corresponds to the least significant bit.
template<size_t N>
constexpr uint16_t grid(const char (&s)[N]) {
    static_assert(N==20,"a grid needs four groups of four steps");
    unsigned out=0,step=0;
    for(char c:s) {
        if(c=='x') out|=1u<<step;
        if(c=='x'||c=='.') ++step;
    }
    return uint16_t(out);
}
struct Beat {
    int kit,swing;
    // 0 mutes the billiards layer, otherwise a 1-based entry in fills.
    int fill;
    uint16_t kick,snare,hat,perc;
};
inline constexpr Beat beats[]{
    // Warm tape: off-grid answers and softer hats.
    {1,57,  2, grid("x... ..x. x... ...x"),grid(".... x... .... x..."),grid("x.x. x.x. x.x. x.x."),grid(".... ...x ..x. ...x")},
    {1,66,  0, grid("x... .... ..x. x..."),grid(".... x... ...x x..."),grid("..x. ..x. ..x. ..xx"),grid(".x.. .... .x.. ...x")},
    {1,57,  0, grid("x..x .... .x.. ..x."),grid(".... x... ...x x..."),grid("x.x. ..xx x.x. ..xx"),grid(".... ..x. .... .x..")},
    {1,62, 13, grid("x... ..x. ...x ...."),grid(".... x... .... x..x"),grid("..x. .x.. ..x. .x.."),grid("...x .... ..x. ....")},
    {1,60,  3, grid("x... ...x x..x ...."),grid(".... x... .... x..."),grid("x.x. ..x. x... ..x."),grid(".x.. ...x .x.. ...x")},
    {1,61,  0, grid("x... ..x. .x.. ...."),grid("...x x... .... x..."),grid("x.xx x.x. x.xx x.x."),grid(".... .... ..x. ...x")},
    {1,56, 23, grid("x... ...x ..x. ...."),grid(".... x... .... x..x"),grid("..x. ..x. ..x. ..x."),grid(".x.. .x.. .x.. ...x")},
    {1,63,  1, grid("x... .... ...x ..x."),grid(".... .... x... ...x"),grid("..x. ...x ..x. ...x"),grid(".... .x.. .... .x..")},
    // Electronic: sparse sub patterns leave room for programmed rolls.
    {0,53,  0, grid("x... ...x ..x. ...x"),grid(".... .... x... ...."),grid("x.x. x.xx x.x. xxxx"),grid(".... ..x. .... ..x.")},
    {0,66,  0, grid("x..x ..x. x..x ...."),grid(".... .... x... ...."),grid("x..x ..x. x..x ..x."),grid(".... .x.. .... ..xx")},
    {0,51,  9, grid("x... ..xx ...x ..x."),grid(".... .... x... ...x"),grid("x.x. .... x.xx .xxx"),grid(".... ...x .... .x..")},
    {0,52, 10, grid("x... ...x .x.. ...."),grid(".... .... x... ...."),grid("x.x. ..xx x.x. .xxx"),grid("...x .... ...x ....")},
    {0,62,  0, grid("x... ..x. ...x ..x."),grid(".... x... .... x..."),grid("..x. ...x ..x. ..xx"),grid(".x.. ...x .x.. ..x.")},
    {0,54,  5, grid("x... x... x... x..."),grid(".... x... .... x..."),grid("..x. ..x. ..x. ..x."),grid("...x ..x. ...x ..xx")},
    {0,50, 18, grid("x... .... ..x. ...."),grid(".... .... x... ...."),grid("..x. ..x. ..x. ..xx"),grid("...x .x.. ...x .xxx")},
    {0,55, 19, grid("x... x..x x... x..."),grid(".... x... .... x..."),grid("..x. ..x. ..x. ..xx"),grid(".x.. .... .x.. ...x")},
    // Tight: stronger backbeats with club and break patterns.
    {2,50,  0, grid("x... x... x... x..."),grid(".... x... .... x..."),grid("..x. ..x. ..x. ..x."),grid("...x .... ...x ....")},
    {2,54, 11, grid("x... .... x.x. ...."),grid(".... x... .... x..."),grid("x.x. x.x. x.x. x.xx"),grid("...x .x.. ...x .x..")},
    {2,57,  0, grid("x..x ..x. .... ..x."),grid(".... x... ...x x..."),grid("x.xx x.x. x.xx x.x."),grid(".... ...x .x.. ....")},
    {2,60,  8, grid("x... ...x ..x. ...x"),grid(".... x... .... x..."),grid("..x. ...x ..x. ..xx"),grid(".x.. .x.. .x.. .x..")},
    {2,52,  0, grid("x... x... x... x..."),grid(".... x... .... x..."),grid("xxxx x.xx xxxx x.xx"),grid("..x. ..x. ..x. ..x.")},
    {2,51, 21, grid("x... x..x x... x..x"),grid(".... .... .... x..."),grid("..x. ..x. ..x. ..x."),grid("...x ..x. ...x ..x.")},
    {2,58,  0, grid("x... ..x. x... ..x."),grid(".... x..x ...x x..."),grid("x.xx x.xx x.xx xxxx"),grid(".... .x.. .... .x..")},
    {2,56, 20, grid("x... ..x. ...x x..."),grid(".... x... .... x..x"),grid("..x. ..x. ..x. xxxx"),grid(".x.. .... .x.. ..xx")},
};
static_assert(sizeof(beats)/sizeof(*beats)==factoryBeatCount);
}
inline FactoryLane factoryLane(size_t i) {
    FactoryLane p;auto& l=p.lane;
    l.enabled=true;l.steps.fill(0);
    auto b=[&](int step,int material,int pitch,double gain,int effect=0,int mix=-1,int rev=-1,int pan=0) {
        const auto k=size_t(step-1);
        l.steps[k]=material;l.semitones[k]=pitch;l.gainDb[k]=gain;l.pan[k]=pan;
        l.fxMask[k]=effect;l.fxMix[k]=mix;l.fxReverse[k]=rev;
    };
    using namespace lane_presets_detail;
    auto applyFill=[&](const Fill& f) {
        l.length=f.length;l.division=f.division;l.swing=f.swing;l.handoff=f.handoff;
        l.breakEnd=f.breakEnd;
        p.palette=f.palette;p.fx.repeats=f.repeats;p.fx.step=f.repeatStep;
        p.fx.ringHz=f.ringHz;p.fx.crushAmount=f.crush;
        for(const auto& h:f.hits)
            if(h.step>0) b(h.step,h.material,h.pitch,h.gain,h.fx,h.mix,h.rev,h.pan);
    };
    if(i>=factoryBeatStart && i<factoryBeatStart+factoryBeatCount) {
        const auto& beat=beats[i-factoryBeatStart];
        if(beat.fill>0) applyFill(fills[size_t(beat.fill-1)]);
        l.length=16;l.division=1;l.handoff=0;l.breakEnd=0;l.swing=beat.swing;
        p.drums=true;p.kit=beat.kit;p.laneMute=beat.fill==0;
        p.drumMasks={beat.kick,beat.snare,beat.hat,beat.perc};
        return p;
    }
    if(i>=factoryClassicCount && i<factoryBeatStart) {
        applyFill(fills[i-factoryClassicCount]);
        return p;
    }
    switch(i) {
        case 0:
            l.swing=58;
            b(4,2,0,-4);b(10,1,7,-6);b(15,2,-2,-7,LaneStutter,32);
            l.pan[3]=-12;l.pan[9]=22;
            p.fx.repeats=2;p.fx.step=3;break;
        case 1:
            l.length=8;
            b(3,2,0,-7);b(6,1,7,-4,LaneReverse,60,1);b(8,1,12,0,LaneReverse,75,1);
            l.pan[2]=-14;l.pan[5]=16;l.pan[7]=24;
            p.palette=3;break;
        case 2:
            l.length=8;l.division=2;
            b(3,3,0,-2,LaneCrush,60);b(5,2,-1,-5,LaneStutter|LaneCrush,67);
            b(8,3,5,0,LaneStutter,63);
            p.fx.crushAmount=.72;p.fx.repeats=3;p.fx.step=4;break;
        case 3:
            l.swing=57;
            b(3,4,0,-3);b(7,1,7,-5,LaneRing,45);b(10,4,0,-2);
            b(14,1,12,-1,LaneReverse|LaneRing,55,0);
            l.pan[2]=-16;l.pan[6]=22;l.pan[9]=-12;l.pan[13]=18;
            p.palette=1;p.fx.ringHz=261.63;break;
        case 4:
            l.swing=64;
            b(2,5,-4,-5);b(4,2,0,-8);b(7,5,0,-2,LaneCrush,40);
            b(12,4,-5,-7);b(15,5,7,-1,LaneStutter,43);
            l.pan[3]=-16;l.pan[11]=20;
            p.palette=2;p.fx.repeats=3;p.fx.step=4;break;
        default:
            l.swing=61;l.handoff=9;l.breakEnd=12;
            b(2,2,0,-7);b(5,5,-3,-5,LaneCrush,35);
            b(7,1,7,-4,LaneStutter,45);b(8,1,12,-2,LaneReverse,68,1);
            b(14,3,0,-7,LaneRing,26,-1,-18);b(16,1,7,-6,0,-1,-1,16);
            l.pan[1]=-12;l.pan[6]=22;l.pan[7]=-16;
            p.palette=3;p.fx.repeats=3;p.fx.step=3;break;
    }
    return p;
}
}
