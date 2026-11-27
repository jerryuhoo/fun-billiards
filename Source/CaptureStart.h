#pragma once

#include "Engine.h"

namespace rb {

// WAV-only origin. Never apply this offset to the preview clock, scheduling, or the
// rendered Take itself. Measure both output channels (a right-only transient counts).
inline size_t captureStart(const Take& take, bool trim) {
    if (!trim) return 0;
    const auto frames = std::max(take.left.size(), take.right.size());
    if (frames == 0 || !(take.rate > 0.) || !std::isfinite(take.rate)) return 0;

    constexpr float onsetFloor = 1.0e-5f; // −100 dBFS: ignore insignificant pre-roll
    constexpr float quietFloor = 1.0f / 8388608.f; // one 24-bit PCM increment
    auto first = frames, firstQuiet = frames;
    auto amplitude = [](const auto& channel, size_t i) {
        return i < channel.size() && std::isfinite(channel[i]) ? std::abs(channel[i]) : 0.f;
    };
    for (size_t i = 0; i < frames; ++i) {
        const auto level = std::max(amplitude(take.left, i), amplitude(take.right, i));
        if (firstQuiet == frames && level >= quietFloor) firstQuiet = i;
        if (level >= onsetFloor) {
            first = i;
            break;
        }
    }
    if (first == frames) first = firstQuiet;
    if (first == frames) return 0; // don't produce an empty export for a silent Take

    // Keep the low-level attack just before detection, without a fade or any rewriting.
    const auto lookback = size_t(std::min(double(frames), std::round(take.rate * .001)));
    const auto onset = first;
    first -= std::min(first, lookback);

    // A designed reverse swell rises gradually; preserve its whole authored lead if
    // detection lands within it (including the landing sample after rounding).
    auto keepReverseLead=[&](const auto& visuals,double phaseTime) {
        for (const auto& visual : visuals) {
            if ((visual.shape & HitInward) == 0u || !std::isfinite(visual.t) ||
                !std::isfinite(visual.life) || visual.t < 0. || visual.life <= 0.) continue;
            const auto start = (phaseTime + visual.t) * take.rate;
            const auto end = (phaseTime + visual.t + visual.life) * take.rate;
            if (start <= double(onset) + .5 && end >= double(onset) - .5)
                first = std::min(first, size_t(std::max(0., std::round(start))));
        }
    };
    keepReverseLead(take.visuals,0.);
    if(take.breakAt>=0.) keepReverseLead(take.breakVisuals,take.breakAt);
    return first;
}

} // namespace rb
