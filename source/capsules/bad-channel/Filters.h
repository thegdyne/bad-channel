#pragma once

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <numbers>

// What Bad Channel's preamps and tape are made of: filters, clipping curves and 4 times oversampling.
namespace capsule
{
// Control changes and the chaos are worked out once every this many samples, counted from the start, so
// the host's buffer size makes no difference.
inline constexpr int tickSamples = 32;

// Not infinite and not NaN. It looks at the bits, because fast maths (on in release builds) lets the compiler
// assume that std::isfinite is always true.
inline bool isSane (double value) noexcept
{
    constexpr auto exponent = std::uint64_t { 0x7ff0000000000000 };
    return (std::bit_cast<std::uint64_t> (value) & exponent) != exponent;
}

inline double dbToGain (double db) noexcept { return std::pow (10.0, db / 20.0); }

// How far a one-pole goes in `samples`, to be there (63%) in `seconds`.
inline double glideOver (double seconds, double rate, double samples = 1.0) noexcept { return 1.0 - std::exp (-samples / (seconds * rate)); }
// A one-pole's step, or what is kept of a decay, per sample at 48 kHz, for `samples` at another rate.
inline double stepAt (double per48k, double rate, double samples = 1.0) noexcept { return 1.0 - std::pow (1.0 - per48k, samples * 48000.0 / rate); }
inline double keepAt (double per48k, double rate, double samples = 1.0) noexcept { return std::pow (per48k, samples * 48000.0 / rate); }

// A value on its way to another.
struct Glide
{
    double now = 0.0, to = 0.0;
    double tick (double step) noexcept { return now += (to - now) * step; }
    void jump() noexcept { now = to; }
};

class Biquad
{
public:
    double tick (double in) noexcept
    {
        const auto out = b0 * in + z1;
        z1 = b1 * in - a1 * out + z2;
        z2 = b2 * in - a2 * out;
        return out;
    }
    void reset() noexcept { z1 = z2 = 0.0; }

    void lowPass (double rate, double hz, double q) noexcept
    {
        const auto [cs, al] = turn (rate, hz, q);
        set ((1.0 - cs) * 0.5, 1.0 - cs, (1.0 - cs) * 0.5, 1.0 + al, -2.0 * cs, 1.0 - al);
    }
    void highPass (double rate, double hz, double q) noexcept
    {
        const auto [cs, al] = turn (rate, hz, q);
        set ((1.0 + cs) * 0.5, -(1.0 + cs), (1.0 + cs) * 0.5, 1.0 + al, -2.0 * cs, 1.0 - al);
    }
    // 6 dB per octave.
    void highPass1 (double rate, double hz) noexcept
    {
        const auto k = std::tan (std::numbers::pi * hz / rate);
        set (1.0, -1.0, 0.0, 1.0 + k, k - 1.0, 0.0);
    }
    void lowShelf (double rate, double hz, double db) noexcept
    {
        const auto a = std::pow (10.0, db / 40.0);
        const auto [cs, al] = turn (rate, hz, std::numbers::sqrt2 * 0.5);
        const auto sq = 2.0 * std::sqrt (a) * al;
        set (a * ((a + 1.0) - (a - 1.0) * cs + sq), 2.0 * a * ((a - 1.0) - (a + 1.0) * cs), a * ((a + 1.0) - (a - 1.0) * cs - sq),
             (a + 1.0) + (a - 1.0) * cs + sq, -2.0 * ((a - 1.0) + (a + 1.0) * cs), (a + 1.0) + (a - 1.0) * cs - sq);
    }
    void highShelf (double rate, double hz, double db) noexcept
    {
        const auto a = std::pow (10.0, db / 40.0);
        const auto [cs, al] = turn (rate, hz, std::numbers::sqrt2 * 0.5);
        const auto sq = 2.0 * std::sqrt (a) * al;
        set (a * ((a + 1.0) + (a - 1.0) * cs + sq), -2.0 * a * ((a - 1.0) + (a + 1.0) * cs), a * ((a + 1.0) + (a - 1.0) * cs - sq),
             (a + 1.0) - (a - 1.0) * cs + sq, 2.0 * ((a - 1.0) - (a + 1.0) * cs), (a + 1.0) - (a - 1.0) * cs - sq);
    }
    void peak (double rate, double hz, double db, double q) noexcept
    {
        const auto a = std::pow (10.0, db / 40.0);
        const auto [cs, al] = turn (rate, hz, q);
        set (1.0 + al * a, -2.0 * cs, 1.0 - al * a, 1.0 + al / a, -2.0 * cs, 1.0 - al / a);
    }

private:
    struct Turn
    {
        double cosine, alpha;
    };
    static Turn turn (double rate, double hz, double q) noexcept
    {
        const auto w = 2.0 * std::numbers::pi * std::clamp (hz, 20.0, rate * 0.45) / rate;
        return { std::cos (w), std::sin (w) / (2.0 * q) };
    }
    void set (double nb0, double nb1, double nb2, double na0, double na1, double na2) noexcept
    {
        b0 = nb0 / na0;
        b1 = nb1 / na0;
        b2 = nb2 / na0;
        a1 = na1 / na0;
        a2 = na2 / na0;
    }

    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0, z1 = 0.0, z2 = 0.0;
};

// tanh, near enough, and exactly 1 from 3 up.
inline double softClip (double x) noexcept
{
    if (x < -3.0)
        return -1.0;
    if (x > 3.0)
        return 1.0;
    const auto x2 = x * x;
    return x * (27.0 + x2) / (27.0 + 9.0 * x2);
}
// Dead straight up to `knee`, then rounds off and never passes knee + room.
inline double rail (double x, double knee, double room) noexcept
{
    const auto size = std::abs (x);
    return size < knee ? x : std::copysign (knee + room * softClip ((size - knee) / room), x);
}

// The curve through p1 and p2, t of the way from one to the other, with their neighbours to shape it.
inline double between (double p0, double p1, double p2, double p3, double t) noexcept
{
    return (((0.5 * (p3 - p0) + 1.5 * (p1 - p2)) * t + p0 - 2.5 * p1 + 2.0 * p2 - 0.5 * p3) * t + 0.5 * (p2 - p0)) * t + p1;
}

// Runs a clipping curve at 4 times the rate, so the harmonics it adds don't fold back as wrong notes: a
// smooth curve through the samples going in, and an 8th order Butterworth before every 4th one is kept.
class Oversampled
{
public:
    void prepare (double rate) noexcept
    {
        constexpr std::array qs { 0.5098, 0.6013, 0.9000, 2.5629 };
        for (std::size_t i = 0; i < filters.size(); ++i)
        {
            filters[i].lowPass (rate * 4.0, rate * 0.45, qs[i]);
            filters[i].reset();
        }
        x1 = x2 = x3 = 0.0;
    }
    template <typename Curve>
    double tick (double in, Curve&& curve) noexcept
    {
        auto out = 0.0;
        for (int i = 1; i <= 4; ++i)
        {
            out = curve (between (x3, x2, x1, in, 0.25 * i));
            for (auto& filter : filters)
                out = filter.tick (out);
        }
        x3 = x2;
        x2 = x1;
        x1 = in;
        return out;
    }

private:
    std::array<Biquad, 4> filters;
    double x1 = 0.0, x2 = 0.0, x3 = 0.0;
};

struct Stereo
{
    double left = 0.0, right = 0.0;
};
}
