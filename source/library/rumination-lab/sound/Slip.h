#pragma once

#include "../../timelooper/TickMath.h"
#include "Frame.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>

namespace rumination
{
// A pitch shifter and phrase follower, after Time Looper's WetSlip. Each voice
// is two taps half a window apart, crossfaded with weights that sum to one, sliding through the
// input so it is heard at another speed. Two voices, the main one and the harmony an interval
// from it, each readable forwards and backwards. Mono in.
class Slip
{
public:
    static constexpr double longestWindow = 0.5;

    struct Settings
    {
        float seconds = 0.08f;
        float feedback = 0.3f, semitones = 0.0f, tone = 0.82f, harmony = 0.6f;
        int direction = 0;   // forward, both, reverse
        int interval = 4;
        bool hold = false;
    };

    void prepare (double newRate)
    {
        rate = newRate;
        line = timelooper::TickLine (static_cast<int> ((1.5 * longestWindow + 0.01) * rate));
        glide = at48k (0.002f, rate);
        window = 0.08 * rate;
        low = 0.0f;
    }

    void set (const Settings& s) noexcept
    {
        settings = s;
        target = std::clamp (static_cast<double> (s.seconds), 0.0027, longestWindow) * rate;
        damping = at48k (0.08f + 0.88f * s.tone, rate);
        // Whole semitones, so modulation plays notes.
        static constexpr std::array intervals { -12.0, 3.0, 4.0, 5.0, 7.0, 12.0, 0.12 };
        const auto semitones = std::round (static_cast<double> (s.semitones));
        const auto interval = static_cast<std::size_t> (std::clamp (s.interval, 0, static_cast<int> (intervals.size()) - 1));
        mainSpeed = std::pow (2.0, semitones / 12.0);
        harmonySpeed = std::pow (2.0, (semitones + intervals[interval]) / 12.0);
    }

    Frame tick (float in) noexcept
    {
        window += (target - window) * static_cast<double> (glide);
        forward += ((settings.direction < 2 ? 1.0f : 0.0f) - forward) * glide;
        backward += ((settings.direction > 0 ? 1.0f : 0.0f) - backward) * glide;

        const auto mainForward = read (0, mainSpeed), mainBackward = read (1, -mainSpeed);
        const auto harmonyForward = read (2, harmonySpeed), harmonyBackward = read (3, -harmonySpeed);
        // Both: forwards towards the left, backwards towards the right.
        const auto both = forward * backward;
        const auto narrow = 1.0f - 0.7f * both;
        const auto trim = 1.4f * (1.0f - 0.25f * both) / (1.0f + 0.4f * settings.harmony);
        const auto f = (mainForward + harmonyForward * settings.harmony) * forward;
        const auto b = (mainBackward + harmonyBackward * settings.harmony) * backward;

        if (!settings.hold)
        {
            const auto back = (mainForward * forward + mainBackward * backward) / std::max (1.0f, forward + backward);
            low += (back - low) * damping;
            line.write (std::tanh (in + low * settings.feedback));
        }
        return { std::tanh ((f + b * narrow) * trim), std::tanh ((f * narrow + b) * trim) };
    }

private:
    float read (std::size_t voice, double speed) noexcept
    {
        auto& phase = phases[voice];
        const auto other = phase >= 0.5 ? phase - 0.5 : phase + 0.5;
        const auto s = std::sin (std::numbers::pi * phase);
        const auto weight = static_cast<float> (s * s);
        const auto span = window - 2.0;
        const auto out = weight * tap (0.5 * window + phase * span) + (1.0f - weight) * tap (0.5 * window + other * span);

        // While writing, the input moves on a sample each sample; held, it stands still.
        const auto advance = settings.hold ? -speed : 1.0 - speed;
        if (std::abs (advance) < 1.0e-9)
        {
            // At normal speed the taps would stand still: settle on one of them.
            const auto step = 0.0594630944 / span;
            phase += std::clamp (0.5 - phase, -step, step);
        }
        else
        {
            phase += advance / span;
            phase -= std::floor (phase);
        }
        return out;
    }

    float tap (double at) const noexcept
    {
        const auto whole = static_cast<int> (at);
        const auto a = line.read (whole), b = line.read (whole + 1);
        return a + (b - a) * static_cast<float> (at - whole);
    }

    double rate = 48000.0, window = 3840.0, target = 3840.0, mainSpeed = 1.0, harmonySpeed = 1.5;
    std::array<double, 4> phases { 0.5, 0.5, 0.5, 0.5 };
    Settings settings;
    timelooper::TickLine line { 1 };
    float glide = 0.002f, damping = 0.8f, low = 0.0f, forward = 1.0f, backward = 0.0f;
};
}
