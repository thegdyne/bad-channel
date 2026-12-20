#pragma once

#include "Frame.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstddef>
#include <numbers>
#include <span>
#include <utility>
#include <vector>

namespace rumination
{
// One side's frequency bins, from 0 Hz to half the sample rate: size / 2 + 1 of them. A full-scale sine
// on a bin reads 1 (0 dB).
using Bins = std::span<std::complex<float>>;

// Stereo sound to frequency bins and back (an STFT): the base of every spectral pedal. A pedal has one,
// and changes the bins in the function it gives to tick:
//
//   spectrum.prepare (512);
//   out = spectrum.tick (in, [&] (Bins left, Bins right) { tilt.apply (left, right); gate.apply (left, right); });
//
// The function is called every `hop` samples, a quarter of the size. If it changes nothing, the sound comes
// out as it went in, `size` samples late: that is the capsule's latencySamples. A bigger size tells close
// and low notes apart better; a smaller one is quicker and keeps hits sharp.
class Spectrum
{
public:
    // A power of two. 512, 1024, 2048 and 4096 are the useful ones.
    void prepare (int newSize)
    {
        size = 16;
        while (size < static_cast<std::size_t> (std::max (newSize, 16)))
            size *= 2;
        hop = size / 4;
        at = sinceFrame = 0;
        work.assign (size, {});
        window.resize (size);
        turns.resize (size / 2);
        reversed.assign (size, 0);
        const auto whole = 2.0 * std::numbers::pi / static_cast<double> (size);
        for (std::size_t i = 0; i < size; ++i)
        {
            window[i] = static_cast<float> (0.5 - 0.5 * std::cos (whole * static_cast<double> (i)));
            for (std::size_t bit = 1; bit < size; bit *= 2)
                if ((i & bit) != 0)
                    reversed[i] |= size / 2 / bit;
        }
        for (std::size_t i = 0; i < turns.size(); ++i)
        {
            const auto angle = -whole * static_cast<double> (i);
            turns[i] = { static_cast<float> (std::cos (angle)), static_cast<float> (std::sin (angle)) };
        }
        for (auto& side : sides)
        {
            side.in.assign (size, 0.0f);
            side.out.assign (size, 0.0f);
            side.bins.assign (size / 2 + 1, {});
        }
    }

    template <typename Change>
    Frame tick (Frame in, Change&& change) noexcept
    {
        const Frame out { std::exchange (sides[0].out[at], 0.0f), std::exchange (sides[1].out[at], 0.0f) };
        sides[0].in[at] = in.left;
        sides[1].in[at] = in.right;
        at = (at + 1) & (size - 1);
        if (++sinceFrame == hop)
        {
            sinceFrame = 0;
            split();
            change (Bins { sides[0].bins }, Bins { sides[1].bins });
            join();
        }
        return out;
    }

private:
    using Complex = std::complex<float>;

    struct Side
    {
        std::vector<float> in, out;
        std::vector<Complex> bins;
    };

    // Both sides go through one transform, left as the real part and right as the imaginary one.
    void split() noexcept
    {
        for (std::size_t i = 0; i < size; ++i)
        {
            const auto from = (at + i) & (size - 1);
            work[i] = { sides[0].in[from] * window[i], sides[1].in[from] * window[i] };
        }
        transform (false);
        const auto half = 2.0f / static_cast<float> (size);   // 4 / size makes a sine read 1; half goes to each
        for (std::size_t k = 0; k <= size / 2; ++k)
        {
            const auto a = work[k], b = std::conj (work[(size - k) & (size - 1)]);
            const auto sum = a + b, difference = a - b;
            sides[0].bins[k] = sum * half;
            sides[1].bins[k] = Complex { difference.imag(), -difference.real() } * half;
        }
    }

    void join() noexcept
    {
        for (const auto k : { std::size_t { 0 }, size / 2 })   // these two have no phase
            work[k] = { sides[0].bins[k].real(), sides[1].bins[k].real() };
        for (std::size_t k = 1; k < size / 2; ++k)
        {
            const auto l = sides[0].bins[k], r = sides[1].bins[k];
            work[k] = { l.real() - r.imag(), l.imag() + r.real() };
            work[size - k] = { l.real() + r.imag(), r.real() - l.imag() };
        }
        transform (true);
        // The window is used twice, and four overlap: their squares add up to 1.5. The bins are 4 times up.
        constexpr auto level = 1.0f / 6.0f;
        for (std::size_t i = 0; i < size; ++i)
        {
            const auto to = (at + i) & (size - 1);
            sides[0].out[to] += work[i].real() * window[i] * level;
            sides[1].out[to] += work[i].imag() * window[i] * level;
        }
    }

    void transform (bool back) noexcept
    {
        for (std::size_t i = 0; i < size; ++i)
            if (reversed[i] > i)
                std::swap (work[i], work[reversed[i]]);
        for (std::size_t half = 1; half < size; half *= 2)
        {
            const auto stride = size / 2 / half;
            for (std::size_t start = 0; start < size; start += 2 * half)
            {
                for (std::size_t k = 0; k < half; ++k)
                {
                    const auto turn = turns[k * stride];
                    const auto sine = back ? -turn.imag() : turn.imag();
                    const auto a = work[start + k], b = work[start + k + half];
                    const Complex turned { b.real() * turn.real() - b.imag() * sine,
                                           b.imag() * turn.real() + b.real() * sine };
                    work[start + k] = a + turned;
                    work[start + k + half] = a - turned;
                }
            }
        }
    }

    std::size_t size = 0, hop = 0, at = 0, sinceFrame = 0;
    std::vector<Complex> work, turns;
    std::vector<float> window;
    std::vector<std::size_t> reversed;
    std::array<Side, 2> sides;
};
}
