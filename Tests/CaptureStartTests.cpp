#include "../Source/CaptureStart.h"
#include <cstdlib>
#include <iostream>
#include <limits>

namespace {
void check(bool ok, const char* reason) {
    if (!ok) {
        std::cerr << reason << '\n';
        std::exit(1);
    }
}
}

int main() {
    rb::Take take;
    take.rate = 48000.;
    check(rb::captureStart(take, true) == 0, "Empty takes use the original origin");
    take.left.resize(20000);
    take.right.resize(20000);
    check(rb::captureStart(take, true) == 0, "Silent takes use the original origin");

    take.left[500] = .00000001f;
    take.right[600] = std::numeric_limits<float>::infinity();
    take.left[1000] = std::numeric_limits<float>::quiet_NaN();
    take.right[6000] = -.125f;
    check(rb::captureStart(take, false) == 0, "Keep mode must never trim");
    check(rb::captureStart(take, true) == 5952, "Should find the right-channel onset and retain 48 frames");

    take.visuals.push_back({5400. / take.rate, {}, rb::HitInward | rb::HitReverse,
                            .6f, 0, 900. / take.rate});
    check(rb::captureStart(take, true) == 5400, "Should preserve the whole audible reverse lead");

    take.visuals.clear();
    take.right[6000] = 0.f;
    take.right[10800] = -2e-6f;
    check(rb::captureStart(take, true) == 10752, "Quiet but 24-bit-representable take should still trim");
    take.left[2] = .01f;
    check(rb::captureStart(take, true) == 0, "Early onset must keep its attack, without underflow");

    take.left[2] = 0.f;
    take.right[10800] = 0.f;
    take.left[7500] = .03f;
    take.rate = 96000.;
    check(rb::captureStart(take, true) == 7404, "Lookback must scale with sample rate");
    take.rate = 0.;
    check(rb::captureStart(take, true) == 0, "Invalid sample rate should preserve the take");
    rb::Params settings;
    settings.lane.enabled = true;
    settings.lane.steps.fill(0);
    settings.lane.steps[1] = 1; // slot 2 at 128 BPM, 1/16
    settings.bpm = 128.;
    const auto sample = std::make_shared<rb::Sample>();
    sample->left.resize(4800, .25f);
    sample->right = sample->left;
    rb::Custom custom{};
    custom[0] = sample;
    const auto straight = rb::render(settings, rb::Bank{}, custom, 48000.);
    check(rb::captureStart(straight, true) == 5625 + 1 - 48,
          "Rendered first onset should match the expected 128 BPM step");
    settings.glitch.reverse = true;
    settings.glitch.reverseLead = true;
    settings.glitch.chance = 1.;
    settings.glitch.mix = 1.;
    const auto reverse = rb::render(settings, rb::Bank{}, custom, 48000.);
    const auto lead = std::find_if(reverse.visuals.begin(), reverse.visuals.end(),
        [](const auto& marker) { return marker.shape & rb::HitInward; });
    check(lead != reverse.visuals.end(), "Engine must actually generate a reverse lead");
    const auto authored = size_t(std::llround(lead->t * reverse.rate));
    const auto cropped = rb::captureStart(reverse, true);
    check(cropped <= authored && authored - cropped <= 48,
          "Real rendered reverse lead must keep its original start within one lookback");
    check(cropped + 2000 < rb::captureStart(straight, true),
          "Trim should start at the reverse lead, not the main dry hit");

    std::cout << "PASS: capture origin, stereo onset, reverse lead, quiet and silent audio\n";
}
