// The shared sound blocks (source/library/), on their own. The example capsule uses none of them,
// so this is what builds and runs them here.

#include "../source/library/rumination-lab/sound/Capacitors.h"
#include "../source/library/rumination-lab/sound/Echo.h"
#include "../source/library/rumination-lab/sound/Looper.h"
#include "../source/library/rumination-lab/sound/Lorenz.h"
#include "../source/library/rumination-lab/sound/Reverb.h"
#include "../source/library/rumination-lab/sound/Slip.h"
#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <memory>

namespace
{
constexpr double rate = 48000.0;
constexpr int second = 48000;

// A tenth of a second of 220 Hz, then silence.
float burstAt (int i)
{
    return i < second / 10 ? 0.5f * std::sin (6.2831853f * 220.0f * static_cast<float> (i) / 48000.0f) : 0.0f;
}

// What came out: how loud it got, and whether every sample was a sensible number.
struct Heard
{
    float peak = 0.0f;
    bool sensible = true;

    void add (float sample)
    {
        sensible = sensible && std::abs (sample) < 8.0f;   // false for a NaN too
        peak = std::max (peak, std::abs (sample));
    }
    void add (rumination::Frame frame)
    {
        add (frame.left);
        add (frame.right);
    }
};
}

TEST_CASE ("Library: the effects sound, and stay in bounds", "[library]")
{
    Heard reverb, echo, slip;
    const auto rev = std::make_unique<rumination::Reverb>();
    rumination::Echo dly;
    rumination::Slip slp;
    rev->prepare (rate);
    rev->set ({});
    dly.prepare (rate);
    dly.set ({});
    slp.prepare (rate);
    slp.set ({});
    for (int i = 0; i < second; ++i)
    {
        const auto in = burstAt (i);
        reverb.add (rev->tick ({ in, in }));
        echo.add (dly.tick ({ in, in }));
        slip.add (slp.tick (in));
    }
    for (const auto& heard : { reverb, echo, slip })
    {
        CHECK (heard.sensible);
        CHECK (heard.peak > 0.001f);
    }
}

TEST_CASE ("Library: the looper plays back what it recorded", "[library]")
{
    const auto looper = std::make_unique<rumination::Looper>();
    looper->prepare (rate);
    rumination::Looper::Settings settings;
    settings.heads[0].loop = true;
    Heard whileRecording, after;
    for (int i = 0; i < second; ++i)
    {
        settings.record = i < second / 2;
        if (i % 32 == 0)
            looper->update (settings);
        (settings.record ? whileRecording : after).add (looper->play ([] (std::size_t, float sample, bool) { return sample; }));
        looper->record (burstAt (i), std::abs (burstAt (i)));
    }
    CHECK (whileRecording.sensible);
    CHECK (whileRecording.peak < 0.001f);
    CHECK (after.sensible);
    CHECK (after.peak > 0.05f);
}

TEST_CASE ("Library: the Lorenz sources move, and a capacitor fires", "[library]")
{
    rumination::Lorenz lorenz;
    auto lowest = lorenz.sources(), highest = lowest;
    for (int i = 0; i < 20000; ++i)
    {
        lorenz.advance (0.001, 1.0);
        const auto now = lorenz.sources();
        for (std::size_t q = 0; q < now.size(); ++q)
        {
            lowest[q] = std::min (lowest[q], now[q]);
            highest[q] = std::max (highest[q], now[q]);
        }
    }
    for (std::size_t q = 0; q < lowest.size(); ++q)
    {
        CHECK (highest[q] - lowest[q] > 0.1f);
        CHECK (lowest[q] >= -1.0f);
        CHECK (highest[q] <= 1.0f);
    }

    rumination::Capacitors capacitors;
    capacitors.prepare (rate);
    rumination::Capacitors::Settings settings;
    capacitors.advance (0.001, settings, lorenz);
    CHECK (capacitors.burst (0) < 0.001f);
    settings.fire[0] = true;
    capacitors.advance (0.001, settings, lorenz);
    CHECK (capacitors.burst (0) > 0.5f);
    Heard burst;
    for (int i = 0; i < second / 10; ++i)
    {
        capacitors.listen (burstAt (i));
        burst.add (capacitors.process (0, burstAt (i), false));
    }
    CHECK (burst.sensible);
    CHECK (burst.peak > 0.001f);
}
