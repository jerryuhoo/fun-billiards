#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Engine.h"
namespace rb::table {
inline const juce::Rectangle<float> frame{42.f,133.f,656.f,410.f};
inline const juce::Rectangle<float> felt{68.f,149.25f,604.f,377.5f};
inline juce::Point<float> project(V p) {
    return {felt.getX()+float(p.x/width)*felt.getWidth(),felt.getY()+float(p.y)*felt.getHeight()};
}
inline V unproject(juce::Point<float> p) {
    return {width*double(p.x-felt.getX())/felt.getWidth(),double(p.y-felt.getY())/felt.getHeight()};
}
inline juce::String laneBallLabel(int semitones) {
    if(semitones==0) return {};
    if(semitones<0) return juce::String::fromUTF8("−")+juce::String(-semitones);
    return juce::String(semitones);
}
inline int socketNear(juce::Point<float> p,float threshold) {
    int hit=-1;
    for(size_t i=0;i<pocketSlots.size();++i) {
        const auto d=project(pocketSlots[i]).getDistanceFrom(p);
        if(d<threshold) {threshold=d;hit=int(i);}
    }
    return hit;
}
}
