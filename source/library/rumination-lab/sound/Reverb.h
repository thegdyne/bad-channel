#pragma once

#include "../../timelooper/ReverbSlot.h"
#include "../../timelooper/reverbs/ReverbTypes.h"
#include "Frame.h"
#include <algorithm>
#include <cstddef>

namespace rumination
{
// Time Looper's Dattorro plate with its types, run at the 62,500 ticks a second it is tuned
// for. The input and output are interpolated between host samples and ticks.
class Reverb
{
public:
    static constexpr double ticksPerSecond = 62500.0;

    struct Settings
    {
        float size = 1.0f, decay = 1.0f;   // times the type's own
        float preDelayMs = 25.6f;
        float highCut = 0.7f;              // 0 darkest to 1 brightest, 0.5 the type's own
        float shimmer = 0.4f;              // the Shimmer type only
        int type = 3;
        bool freeze = false;
    };

    void prepare (double rate) noexcept
    {
        increment = ticksPerSecond / rate;
        phase = 0.0;
        slot.setSpread (true, 1.0f);
    }

    void set (const Settings& s) noexcept
    {
        namespace types = timelooper::reverbtype;
        constexpr std::size_t shimmerType = 6;
        const auto type = static_cast<std::size_t> (std::clamp (s.type, 0, static_cast<int> (types::count) - 1));
        auto voicing = types::preset (type);
        voicing.reverb.size *= s.size;
        voicing.reverb.decay *= s.decay;
        voicing.reverb.brightness *= types::brightnessFactor (s.highCut);
        voicing.preDelayTicks = s.preDelayMs * static_cast<float> (ticksPerSecond / 1000.0);
        voicing.earlySpanTicks *= s.size;
        if (type == shimmerType)
            voicing.shimmer = s.shimmer;
        slot.setVoicing (voicing);
        // Time Looper's Time and Modify, at their defaults: the types are voiced for these.
        slot.set (0.5f, 0.5f, s.freeze);
    }

    Frame tick (Frame in) noexcept
    {
        const auto before = phase;
        phase += increment;
        const auto due = static_cast<int> (phase);
        phase -= due;
        for (int k = 1; k <= due; ++k)
        {
            const auto along = static_cast<float> ((k - before) / increment);
            previous = latest;
            slot.tick (last.left + along * (in.left - last.left), last.right + along * (in.right - last.right), latest.left, latest.right);
        }
        last = in;
        const auto since = static_cast<float> (phase);
        return { previous.left + since * (latest.left - previous.left), previous.right + since * (latest.right - previous.right) };
    }

private:
    timelooper::ReverbSlotOf<timelooper::DattorroReverb> slot;
    double increment = 1.0, phase = 0.0;
    Frame last, previous, latest;
};
}
