#include "../Source/DrumBank.h"
#include <cassert>
#include <numeric>

int main()
{
    constexpr double rate = 48000.0;
    std::array<double, 16> times{};
    times[1] = 0.1376;
    times[8] = 1.167;
    const auto empty = rb::renderDrums ({0, 0, 0, 0}, 0, 8, times, rate);
    assert (empty.hits == 0 && empty.left.empty() && empty.right.empty());
    assert (rb::renderDrums ({0x0100, 0, 0, 0}, 0, 8, times, rate).hits == 0);
    assert (rb::renderDrums ({1, 0, 0, 0}, -1, 8, times, rate).hits == 0);
    assert (rb::renderDrums ({1, 0, 0, 0}, 1, 8, times, 0).hits == 0);
    assert (rb::renderDrums ({1, 0, 0, 0}, 1, 8, times, std::nan ("")).hits == 0);

    std::array<std::vector<float>, 12> voices;
    for (int kit = 0; kit < 3; ++kit)
    {
        for (int role = 0; role < 4; ++role)
        {
            std::array<std::uint16_t, 4> mask{};
            mask[role] = 2;
            const auto voice = rb::renderDrums (mask, kit, 16, times, rate);
            assert (voice.hits == 1 && voice.left.size() == voice.right.size());
            const auto start = static_cast<std::size_t> (std::llround (times[1] * rate));
            assert (std::all_of (voice.left.begin(), voice.left.begin() + start,
                                [] (float x) { return x == 0.0f; }));
            assert (voice.left[start] == 0.0f && std::abs (voice.left[start + 1]) > 1e-7f);
            const auto energy = std::inner_product (voice.left.begin(), voice.left.end(), voice.left.begin(), 0.);
            assert (energy > 0.02);
            assert (role == 0 ? voice.left == voice.right : voice.left != voice.right);
            voices[kit * 4 + role] = voice.left;
        }
    }
    for (int i = 0; i < 12; ++i)
        for (int j = i + 1; j < 12; ++j)
            assert (voices[i] != voices[j]);
    const auto dense = rb::renderDrums ({0xffff, 0xffff, 0xffff, 0xffff}, 2, 16, times, rate);
    assert (dense.hits == 64 && dense.left.size() == dense.right.size());
    for (float sample : dense.left)
        assert (std::isfinite (sample) && std::abs (sample) <= 0.970001f);
}
