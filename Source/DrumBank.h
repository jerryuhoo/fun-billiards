#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>
#include "Sample.h"

namespace rb
{
inline constexpr const char* drumKitNames[] = { "Velvet 808", "Dust Room", "Chrome Lab" };
inline constexpr int drumRows = 4;
using DrumSamples = std::array<Ref, drumRows>;

struct DrumLayer
{
    std::vector<float> left, right;
    std::size_t hits = 0;
};

namespace drum_detail
{
constexpr double tau = 6.283185307179586;

inline double noise (std::uint32_t& state)
{
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return static_cast<double> (state >> 8) / 8388607.5 - 1.0;
}

inline double oscillator (double base, double sweep, double sweepTime, double t)
{
    return tau * (base * t + sweep * sweepTime * (-std::expm1 (-t / sweepTime)));
}

inline DrumLayer oneShot (int kit, int role, double rate)
{
    // Four different drum-machine architectures: swept oscillator, wires and
    // membranes, inharmonic metal, and pitched resonators with noise or FM.
    constexpr double duration[3][4] = {
        { 0.37, 0.18, 0.061, 0.19 },
        { 0.22, 0.25, 0.083, 0.16 },
        { 0.28, 0.14, 0.10,  0.23 }
    };
    constexpr double gain[3][4] = {
        { 0.64, 0.35, 0.19, 0.25 },
        { 0.58, 0.40, 0.19, 0.26 },
        { 0.61, 0.38, 0.18, 0.27 }
    };
    const auto samples = static_cast<std::size_t> (std::ceil (duration[kit][role] * rate));
    DrumLayer out { std::vector<float> (samples), std::vector<float> (samples), 1 };
    std::uint32_t seed = 0x4fa38159u + static_cast<std::uint32_t> (kit * 991 + role * 29);
    std::uint32_t stereoSeed = seed ^ 0x6981a331u;
    double low = 0.0, slower = 0.0, stereoLow = 0.0;
    const double a = 1.0 - std::exp (-tau * 1900.0 / rate);
    const double b = 1.0 - std::exp (-tau * 440.0 / rate);
    for (std::size_t i = 0; i < samples; ++i)
    {
        const double t = static_cast<double> (i) / rate;
        const auto decay = [t] (double time) { return std::exp (-t / time); };
        const auto sinHz = [t, rate] (double hz) { return std::sin (tau * std::min (hz, rate * 0.44) * t); };
        const double white = noise (seed), widthNoise = noise (stereoSeed);
        low += a * (white - low);
        slower += b * (white - slower);
        stereoLow += a * (widthNoise - stereoLow);
        const double bright = white - low, mid = low - slower;
        double sample = 0.0;
        if (role == 0)
        {
            const double phase = oscillator (kit == 0 ? 46.0 : kit == 1 ? 59.0 : 53.0,
                                             kit == 0 ? 108.0 : kit == 1 ? 142.0 : 168.0,
                                             kit == 1 ? 0.015 : 0.009, t);
            const double body = std::sin (phase) * decay (kit == 0 ? 0.105 : kit == 1 ? 0.045 : 0.068);
            sample = kit == 0 ? 0.94 * body + 0.14 * sinHz (127) * decay (0.021)
                   : kit == 1 ? 0.91 * body + 0.25 * mid * decay (0.022) + 0.08 * sinHz (101) * decay (0.047)
                              : std::tanh (2.0 * body) * 0.97 + 0.28 * bright * decay (0.005);
        }
        else if (role == 1)
        {
            const double wires = 0.69 * bright + 0.62 * mid;
            sample = kit == 0 ? 0.77 * wires * decay (0.042) + (0.35 * sinHz (177) + 0.20 * sinHz (335)) * decay (0.038)
                   : kit == 1 ? 0.83 * mid * decay (0.067) + (0.38 * sinHz (149) + 0.23 * sinHz (241)) * decay (0.044)
                                        + 0.42 * wires * (decay (0.028) + 0.22 * std::exp (-std::abs (t - 0.015) / 0.003))
                              : 0.70 * wires * decay (0.049) + 0.40 * std::sin (tau * 204 * t + 1.8 * sinHz (917)) * decay (0.019);
        }
        else if (role == 2)
        {
            const double metal = sinHz (3127) + 0.72 * sinHz (4919) + 0.43 * sinHz (6359);
            sample = kit == 0 ? (0.87 * bright + 0.29 * metal) * decay (0.017)
                   : kit == 1 ? (0.76 * bright + 0.43 * mid + 0.16 * metal) * decay (0.028)
                              : (0.58 * bright + 0.33 * metal * sinHz (1287)) * decay (0.031);
        }
        else
        {
            sample = kit == 0 ? 0.78 * std::sin (oscillator (161, 81, 0.014, t)) * decay (0.039) + 0.28 * mid * decay (0.011)
                   : kit == 1 ? (0.58 * sinHz (472) + 0.26 * sinHz (707)) * decay (0.032)
                                        + 0.23 * sinHz (1017) * decay (0.014) + 0.27 * mid * decay (0.02)
                              : 0.70 * std::sin (tau * 576 * t + 2.7 * sinHz (843) * decay (0.058)) * decay (0.053)
                                        + 0.26 * sinHz (1387) * decay (0.065) + 0.13 * bright * decay (0.007);
        }
        constexpr double pan[4] = { 0.0, -0.05, 0.20, -0.16 };
        const double cross = role == 0 ? 0.0 : (widthNoise - stereoLow) * 0.12 * decay (0.030);
        const double attack = std::min (1.0, t / (role == 0 ? 0.0012 : 0.0006));
        const double tail = std::min (1.0, (duration[kit][role] - t) / 0.006);
        const double level = gain[kit][role] * attack * tail;
        out.left[i]  = static_cast<float> (level * (sample * (1.0 - pan[role]) + cross));
        out.right[i] = static_cast<float> (level * (sample * (1.0 + pan[role]) - cross));
    }
    return out;
}
} // namespace drum_detail

// seconds and mask bits share the same zero-based step index. The arranger owns
// tempo, swing and offsets; all four voices share its exact step times.
inline DrumLayer renderDrumVoice (int kit, int role, double rate, const Ref& sample = {})
{
    if (!sample || sample->left.empty() || !(sample->rate > 0.0))
        return drum_detail::oneShot (kit, role, rate);

    const auto sourceFrames = sample->left.size();
    const auto frames = static_cast<std::size_t> (std::ceil (sourceFrames * rate / sample->rate));
    DrumLayer voice { std::vector<float> (frames), std::vector<float> (frames), 1 };
    const auto& right = sample->right.size() == sourceFrames ? sample->right : sample->left;
    for (std::size_t i = 0; i < frames; ++i)
    {
        const auto position = i * sample->rate / rate;
        const auto index = std::min (static_cast<std::size_t> (position), sourceFrames - 1);
        const auto next = std::min (index + 1, sourceFrames - 1);
        const auto fraction = static_cast<float> (position - index);
        voice.left[i] = sample->left[index] + (sample->left[next] - sample->left[index]) * fraction;
        voice.right[i] = right[index] + (right[next] - right[index]) * fraction;
    }
    return voice;
}

inline DrumLayer renderDrums (const std::array<std::uint16_t, 4>& masks, int kit, int count,
                              const std::array<double, 16>& seconds, double rate, const DrumSamples& samples = {})
{
    DrumLayer result;
    if (kit < 0 || kit >= static_cast<int> (sizeof (drumKitNames) / sizeof (drumKitNames[0]))
        || !std::isfinite (rate) || rate < 1000.0 || rate > 768000.0)
        return result;
    count = std::clamp (count, 0, static_cast<int> (seconds.size()));
    for (int role = 0; role < static_cast<int> (masks.size()); ++role)
    {
        if (masks[role] == 0)
            continue;
        DrumLayer voice;
        for (int i = 0; i < count; ++i)
        {
            if (!(masks[role] & (std::uint16_t { 1 } << i)))
                continue;
            // Six beats per dotted whole note, 16 steps, and a minimum tempo of 30 BPM.
            if (!std::isfinite (seconds[i]) || seconds[i] < 0.0 || seconds[i] > 192.0)
                continue;
            if (voice.left.empty())
                voice = renderDrumVoice (kit, role, rate, samples[role]);
            const auto start = static_cast<std::size_t> (std::llround (seconds[i] * rate));
            const auto end = start + voice.left.size();
            if (end > result.left.size())
            {
                result.left.resize (end, 0.f);
                result.right.resize (end, 0.f);
            }
            // Keep the downbeat solid; use lighter hats on odd subdivisions.
            const float gain = role == 2 ? (i % 2 == 0 ? 1.f : 0.74f)
                             : role == 3 ? (i % 4 == 0 ? 1.f : 0.86f) : 1.f;
            for (std::size_t j = 0; j < voice.left.size(); ++j)
            {
                result.left[start + j] += voice.left[j] * gain;
                result.right[start + j] += voice.right[j] * gain;
            }
            ++result.hits;
        }
    }
    const auto peakShape = [] (float x) {
        const float magnitude = std::abs (x);
        return magnitude <= 0.72f ? x
             : std::copysign (0.72f + 0.25f * std::tanh ((magnitude - 0.72f) / 0.25f), x);
    };
    for (std::size_t i = 0; i < result.left.size(); ++i)
    {
        result.left[i] = peakShape (result.left[i]);
        result.right[i] = peakShape (result.right[i]);
    }
    return result;
}
} // namespace rb
