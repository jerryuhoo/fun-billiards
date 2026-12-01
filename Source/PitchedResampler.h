#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>
#include "Sample.h"

namespace rb {
// Collision takes are rendered on the worker, not in the audio callback. Keep a
// small per-take cache so ratchets and repeated pitches reuse their coefficients.
class PitchedResampler
{
    static constexpr double pi=3.14159265358979323846;
    struct Kernel
    {
        int key=0,half=0,phases=0;
        std::size_t lastUsed=0;
        std::vector<float> taps;
    };
    std::array<Kernel,8> cache;
    std::size_t next=0;

public:
    const Kernel* kernel(double increment)
    {
        if(!(increment>1.000000001) || !std::isfinite(increment)) return nullptr;
        // Round up (never relax the anti-alias cutoff) in quarter-semitone bands.
        // 384 kHz sources at +48 st into an 8 kHz render need at most 768x.
        const int key=std::max(1,int(std::ceil(std::log2(std::min(increment,768.))*48.)));
        ++next;
        for(auto& k:cache) if(k.key==key) { k.lastUsed=next; return &k; }
        auto& k=*std::min_element(cache.begin(),cache.end(),
            [](const Kernel& a,const Kernel& b) { return a.lastUsed<b.lastUsed; });
        k.lastUsed=next;
        const auto upper=std::exp2(key/48.);
        // Scale support as source/host ratio grows so that extreme sample rates
        // or transposition retain enough stopband rejection.
        k.half=int(std::ceil(19.*upper));
        k.phases=upper<4.?128:upper<16.?64:upper<64.?32:8;
        const auto stride=std::size_t(k.half*2);
        k.taps.resize(stride*std::size_t(k.phases+1));
        const auto cutoff=.4175/upper;
        for(int phase=0;phase<=k.phases;++phase)
        {
            auto* w=k.taps.data()+std::size_t(phase)*stride;
            const double frac=double(phase)/k.phases;
            double sum=0.;
            for(int i=-k.half+1;i<=k.half;++i)
            {
                const double x=i-frac, rad=pi*x/k.half, q=2.*pi*cutoff*x;
                const double window=.42+.5*std::cos(rad)+.08*std::cos(2.*rad);
                const double coefficient=2.*cutoff*(std::abs(q)<1.e-10?1.:std::sin(q)/q)*window;
                w[i+k.half-1]=float(coefficient);
                sum+=coefficient;
            }
            for(std::size_t i=0;i<stride;++i) w[i]=float(w[i]/sum);
        }
        k.key=key;
        return &k;
    }

    struct Stereo { double left,right; };

    static Stereo read(const std::vector<float>& left,const std::vector<float>& right,
                       double position,const Kernel* k)
    {
        const auto center=std::size_t(position);
        const auto frac=position-double(center);
        const bool stereo=left.size()==right.size();
        // Preserve the original unity/interpolating branch and cost.
        if(!k)
        {
            if(center>=left.size()) return {};
            const auto next=center+1;
            if(next>=left.size()) return {left[center]*(1.-frac), stereo?right[center]*(1.-frac):left[center]*(1.-frac)};
            const auto l=left[center]+frac*(left[next]-left[center]);
            return {l,stereo?right[center]+frac*(right[next]-right[center]):l};
        }
        return readFiltered(left,right,center,frac,stereo,*k);
    }

private:
    static Stereo readFiltered(const std::vector<float>& left,const std::vector<float>& right,
                               std::size_t center,double frac,bool stereo,const Kernel& kernel)
    {
        const auto* k=&kernel;
        const auto first=std::ptrdiff_t(center)-k->half+1;
        const auto stride=std::ptrdiff_t(k->half)*2;
        const auto phase=int(frac*k->phases+.5);
        const auto begin=std::max(std::ptrdiff_t(0),-first);
        const auto end=std::min(stride,std::ptrdiff_t(left.size())-first);
        if(begin>=end) return {};
        const auto* w=k->taps.data()+std::ptrdiff_t(phase)*stride+begin;
        const auto* a=left.data()+(first+begin);
        const auto length=end-begin;
        const auto* b=stereo?right.data()+(first+begin):a;
        // Four independent partial sums let compilers pack the FIR dot product
        // into SIMD without requiring target-specific code or fast-math flags.
        const auto dot=[&](const float* channel) {
            std::array<float,4> lane{};
            std::ptrdiff_t i=0;
            for(;i+4<=length;i+=4)
                for(int j=0;j<4;++j) lane[j]+=channel[i+j]*w[i+j];
            float sum=(lane[0]+lane[1])+(lane[2]+lane[3]);
            for(;i<length;++i) sum+=channel[i]*w[i];
            return sum;
        };
        const auto l=dot(a),r=stereo?dot(b):l;
        return {l,r};
    }
};

// Prepare imported voices on the render worker, using the same anti-alias
// filter as pitched collisions. Mono sources retain a single channel.
inline Sample resampleAtRate(const Sample& source,double rate)
{
    Sample output;
    output.rate=rate;
    if(source.left.empty() || !std::isfinite(rate) || rate<=0. ||
       !std::isfinite(source.rate) || source.rate<=0.) return output;
    if(rate==source.rate) return source;
    const auto increment=source.rate/rate;
    const auto frames=static_cast<std::size_t>(std::ceil(source.left.size()/increment));
    output.left.resize(frames);
    const bool stereo=source.right.size()==source.left.size();
    if(stereo) output.right.resize(frames);

    PitchedResampler resampler;
    const auto* filter=resampler.kernel(increment);
    const auto last=double(source.left.size()-1);
    for(std::size_t i=0;i<frames;++i) {
        const auto sample=resampler.read(source.left,source.right,std::min(i*increment,last),filter);
        output.left[i]=float(sample.left);
        if(stereo) output.right[i]=float(sample.right);
    }
    return output;
}
}
