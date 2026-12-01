#include "../Source/DrumBank.h"
#include <cstdlib>
#include <iostream>
#include <numeric>

static void check(bool ok,const char* message)
{
    if(!ok) {std::cerr<<message<<'\n';std::exit(1);}
}

int main()
{
    constexpr double rate = 48000.0;
    std::array<double, 16> times{};
    times[1] = 0.1376;
    times[8] = 1.167;
    const auto empty = rb::renderDrums ({0, 0, 0, 0}, 0, 8, times, rate);
    check(empty.hits == 0 && empty.left.empty() && empty.right.empty(),"An empty pattern must be silent");
    check(rb::renderDrums({0x0100,0,0,0},0,8,times,rate).hits==0,"Hidden drum steps must be silent");
    check(rb::renderDrums({1,0,0,0},-1,8,times,rate).hits==0,"Invalid drum kit");
    check(rb::renderDrums({1,0,0,0},1,8,times,0).hits==0,"Invalid output rate");
    check(rb::renderDrums({1,0,0,0},1,8,times,std::nan("")).hits==0,"Non-finite output rate");
    check(rb::renderDrumVoice(-1,0,rate).left.empty() && rb::renderDrumVoice(0,rb::drumRows,rate).left.empty(),
          "A direct audition must reject invalid kit or row indices");

    std::array<std::vector<float>, 12> voices;
    for (int kit = 0; kit < 3; ++kit)
    {
        for (int role = 0; role < 4; ++role)
        {
            std::array<std::uint16_t, 4> mask{};
            mask[role] = 2;
            const auto voice = rb::renderDrums (mask, kit, 16, times, rate);
            check(voice.hits == 1 && voice.left.size() == voice.right.size(),"Missing stereo drum hit");
            const auto start = static_cast<std::size_t> (std::llround (times[1] * rate));
            check(voice.left.size()>start+1 && std::all_of(voice.left.begin(),voice.left.begin()+start,
                  [](float x){return x==0.f;}),"Drum onset must follow the programmed step");
            check(voice.left[start]==0.f && std::abs(voice.left[start+1])>1.e-7f,"Missing drum attack");
            const auto energy = std::inner_product (voice.left.begin(), voice.left.end(), voice.left.begin(), 0.);
            check(energy>0.02,"Factory drum voice is silent");
            check(role==0?voice.left==voice.right:voice.left!=voice.right,"Incorrect factory stereo image");
            voices[kit * 4 + role] = voice.left;
        }
    }
    for (int i = 0; i < 12; ++i)
        for (int j = i + 1; j < 12; ++j)
            check(voices[i]!=voices[j],"Duplicate factory drum voice");
    const auto dense = rb::renderDrums ({0xffff, 0xffff, 0xffff, 0xffff}, 2, 16, times, rate);
    check(dense.hits==64 && dense.left.size()==dense.right.size(),"Dense drum mix lost a hit or channel");
    for (float sample : dense.left)
        check(std::isfinite(sample) && std::abs(sample)<=0.970001f,"Drum mix exceeded its output ceiling");
}
