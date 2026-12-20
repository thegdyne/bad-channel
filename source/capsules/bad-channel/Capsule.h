#pragma once

#include "Degrade.h"
#include "Parameters.h"
#include "Preamps.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>

// Bad Channel: one preamp, the other, or the first into the second (Preamps.h), then a failing tape machine with
// dying capacitors (Degrade.h), then Output and a safety limiter. The page is ui/index.html.
namespace capsule
{
// The window's opening size, 0.8 of the page's stage (1240 x 925): the page scales itself to fit.
inline constexpr int editorWidth = 992;
inline constexpr int editorHeight = 740;

// What each Flavour sets its preamp's knobs to, in the order of ftKnobs and ebKnobs, then the 8-bus's Low Cut and
// EQ In. The page gets these from live(), so this is the only copy.
inline constexpr std::array ftKnobs { &param::ftTrim, &param::ftLow, &param::ftMid, &param::ftMidFreq, &param::ftHigh, &param::ftLevel };
inline constexpr std::array ebKnobs {
    &param::ebTrim, &param::ebLow, &param::ebLoMid, &param::ebLoMidFreq, &param::ebHiMid, &param::ebHiMidFreq, &param::ebHiMidWidth, &param::ebHigh
};
inline constexpr std::array ebButtons { &param::ebLowCut, &param::ebEqIn };
inline constexpr std::size_t ftRow = ftKnobs.size(), ebRow = ebKnobs.size() + ebButtons.size();
inline constexpr std::array<float, 4 * ftRow> ftFlavours {
    14.0f, 0.0f, 0.0f, 1000.0f, 0.0f, 0.0f,        // Neutral
    22.0f, 6.5f, 2.5f, 420.0f, -3.5f, -2.0f,       // Warm
    26.0f, 5.5f, -9.0f, 850.0f, 4.5f, 2.0f,        // Scoop
    32.0f, -4.0f, 7.5f, 2600.0f, 8.0f, 4.0f        // Fizz
};
inline constexpr std::array<float, 4 * ebRow> ebFlavours {
    14.0f, 0.0f, 0.0f, 300.0f, 0.0f, 3000.0f, 2.0f, 0.0f, 0.0f, 1.0f,          // Neutral
    30.0f, 7.5f, -3.0f, 260.0f, 4.0f, 2400.0f, 1.2f, 2.5f, 1.0f, 1.0f,         // Punch
    35.0f, 8.5f, -10.0f, 550.0f, -4.5f, 1800.0f, 1.5f, 7.0f, 0.0f, 1.0f,       // Scoop
    40.0f, -4.5f, 3.5f, 1100.0f, 9.5f, 4800.0f, 0.9f, 10.5f, 1.0f, 1.0f        // Crisp
};

struct Settings
{
    PreampSettings preamps;
    DegradeSettings degrade;
    double outputDb = 0.0;
    int ftFlavour = 0, ebFlavour = 0;
    bool bang = false, ftReset = false, ebReset = false;
};

class Capsule
{
public:
    // A bang and the tape's delay ring on this long.
    static constexpr double tailSeconds = 1.0;
    // The momentary ones, and the Flavours: those are actions, so a project comes back with its knobs as they
    // were left, and nothing sets them again.
    static constexpr std::array notSaved { param::bang.id, param::ftReset.id, param::ebReset.id, param::fine.id, param::ftFlavour.id, param::ebFlavour.id };
    static constexpr const params::BoolParameter* midiFine = &param::fine;

    Capsule() : Capsule (freshSeed()) {}
    explicit Capsule (std::uint32_t firstSeed) : seed (firstSeed) {}

    template <typename Get>
    static Settings read (Get&& get) noexcept
    {
        const auto number = [&] (const auto& knob) { return static_cast<double> (get (knob)); };
        const auto part = [&] (const auto& knob) { return static_cast<double> (get (knob)) / 100.0; };
        const auto isOn = [&] (const auto& button) { return get (button) >= 0.5f; };
        const auto index = [&] (const auto& choice) { return std::clamp (static_cast<int> (std::lround (get (choice))), 0, choice.count - 1); };

        Settings s;
        s.preamps.which = static_cast<PreampSettings::Which> (index (param::preamp));
        s.preamps.ftTrim = number (param::ftTrim);
        s.preamps.ftLow = number (param::ftLow);
        s.preamps.ftMid = number (param::ftMid);
        s.preamps.ftMidFreq = number (param::ftMidFreq);
        s.preamps.ftHigh = number (param::ftHigh);
        s.preamps.ftLevel = number (param::ftLevel);
        s.preamps.ebTrim = number (param::ebTrim);
        s.preamps.ebLow = number (param::ebLow);
        s.preamps.ebLoMid = number (param::ebLoMid);
        s.preamps.ebLoMidFreq = number (param::ebLoMidFreq);
        s.preamps.ebHiMid = number (param::ebHiMid);
        s.preamps.ebHiMidFreq = number (param::ebHiMidFreq);
        s.preamps.ebHiMidWidth = number (param::ebHiMidWidth);
        s.preamps.ebHigh = number (param::ebHigh);
        s.preamps.ebLowCut = isOn (param::ebLowCut);
        s.preamps.ebEqIn = isOn (param::ebEqIn);

        s.degrade.on = isOn (param::degrade);
        s.degrade.slow = index (param::tapeSpeed) == 0;
        s.degrade.noise = static_cast<DegradeSettings::NoiseReduction> (index (param::noiseRed));
        s.degrade.drive = part (param::tapeDrive);
        s.degrade.wear = part (param::tapeWear);
        s.degrade.drift = part (param::tapeDrift);
        s.degrade.dropouts = part (param::tapeDropout);
        s.degrade.hiss = part (param::tapeHiss);
        s.degrade.leak = part (param::capLeak);
        s.degrade.bangs = part (param::capBangs);
        s.degrade.damage = part (param::damage);
        s.degrade.mix = part (param::mix);

        s.outputDb = number (param::output);
        s.ftFlavour = index (param::ftFlavour);
        s.ebFlavour = index (param::ebFlavour);
        s.bang = isOn (param::bang);
        s.ftReset = isOn (param::ftReset);
        s.ebReset = isOn (param::ebReset);
        return s;
    }

    void prepare (double newRate, const Settings& settings)
    {
        rate = newRate;
        last = settings;
        preamps.prepare (rate, settings.preamps);
        degrade.prepare (rate, settings.degrade, seed);
        output.to = dbToGain (settings.outputDb);
        output.jump();
        outputStep = glideOver (0.005, rate);
        untilTick = 0;
        columnLength = std::max (1, static_cast<int> (std::lround (rate / 60.0)));
        startColumn();
        shownRate.store (static_cast<float> (rate), std::memory_order_relaxed);
    }

    // In place, stereo.
    void process (float* left, float* right, int samples, const Settings& settings) noexcept
    {
        takePresses (settings);
        output.to = dbToGain (settings.outputDb);
        auto peakLeft = 0.0f, peakRight = 0.0f;
        for (int i = 0; i < samples; ++i)
        {
            if (--untilTick <= 0)
            {
                untilTick = tickSamples;
                preamps.control (settings.preamps);
                degrade.control (settings.degrade);
                showTick();
            }
            const auto in = [] (float sample) {
                const auto value = static_cast<double> (sample);
                return isSane (value) ? std::clamp (value, -100.0, 100.0) : 0.0;
            };
            const auto sound = degrade.tick (preamps.tick ({ in (left[i]), in (right[i]) }));
            const auto gain = output.tick (outputStep);
            auto outLeft = limit (sound.left * gain), outRight = limit (sound.right * gain);
            if (! (isSane (outLeft) && isSane (outRight)))
            {
                // It can't get here from a sane input. If it ever does, start again and stay quiet this once.
                failed = true;
                outLeft = outRight = 0.0;
            }
            left[i] = static_cast<float> (outLeft);
            right[i] = static_cast<float> (outRight);
            peakLeft = std::max (peakLeft, std::abs (left[i]));
            peakRight = std::max (peakRight, std::abs (right[i]));
            showSample (0.5 * (outLeft + outRight));
        }
        if (std::exchange (failed, false))
            prepare (rate, settings);
        raise (shownPeaks[0], peakLeft);
        raise (shownPeaks[1], peakRight);
    }

    // The knobs a Flavour or a Reset moves. The plugin sets them.
    template <typename Out>
    void takeMoves (Out&& out) noexcept
    {
        if (const auto row = std::exchange (ftMoves, -1); row >= 0)
        {
            const auto* values = &ftFlavours[static_cast<std::size_t> (row) * ftRow];
            for (const auto* knob : ftKnobs)
                out (*knob, *values++);
        }
        if (const auto row = std::exchange (ebMoves, -1); row >= 0)
        {
            const auto* values = &ebFlavours[static_cast<std::size_t> (row) * ebRow];
            for (const auto* knob : ebKnobs)
                out (*knob, *values++);
            for (const auto* button : ebButtons)
                out (*button, *values++);
        }
        if (std::exchange (ftHome, false))
            out (param::ftFlavour, 0.0f);
        if (std::exchange (ebHome, false))
            out (param::ebFlavour, 0.0f);
    }

    // For the page, from the message thread.
    template <typename Out>
    void live (Out&& out)
    {
        const auto take = [] (const std::atomic<float>& value) { return value.load (std::memory_order_relaxed); };
        // The output's peaks since the last call.
        const std::array peaks { shownPeaks[0].exchange (0.0f, std::memory_order_relaxed), shownPeaks[1].exchange (0.0f, std::memory_order_relaxed) };
        out ("out", peaks);
        const std::array rateNow { take (shownRate) };
        out ("rate", rateNow);
        out ("ftFlavours", ftFlavours);
        out ("ebFlavours", ebFlavours);

        std::array<float, 4> four {};
        const auto send = [&] (const char* name, const std::array<std::atomic<float>, 4>& values) {
            for (std::size_t i = 0; i < four.size(); ++i)
                four[i] = take (values[i]);
            out (name, four);
        };
        send ("charge", shownCharge);
        send ("burst", shownBurst);
        send ("state", shownState);   // the clipping, 4-track and 8-bus; the bang's flash; the leak's Hz

        // The last 4 seconds or so, oldest first. The tape's place and the dropouts at half the detail.
        const auto oldest = columnAt.load (std::memory_order_acquire);
        std::array<float, columns> low {}, high {};
        std::array<float, columns / 2> place {}, left {};
        for (std::size_t i = 0; i < columns; ++i)
        {
            const auto k = (oldest + i) % columns;
            low[i] = take (columnLow[k]);
            high[i] = take (columnHigh[k]);
            place[i / 2] = take (columnPlace[k]);
            left[i / 2] = i % 2 == 0 ? take (columnLeft[k]) : std::min (left[i / 2], take (columnLeft[k]));
        }
        out ("low", low);
        out ("high", high);
        out ("drift", place);
        out ("drop", left);
    }

private:
    static constexpr std::size_t columns = 256;
    using Column = std::array<std::atomic<float>, columns>;

    // Different for every copy of the plugin, so two of them never fail at the same moments.
    static std::uint32_t freshSeed() noexcept
    {
        static std::atomic<std::uint32_t> copies { 0 };
        const auto now = static_cast<std::uint64_t> (std::chrono::steady_clock::now().time_since_epoch().count());
        const auto mixed = (now + 0x9e3779b97f4a7c15u * (copies.fetch_add (1) + 1u)) * 0xbf58476d1ce4e5b9u;
        return static_cast<std::uint32_t> (mixed >> 32);
    }

    // Dead straight up to 0.8 and never past 0.97.
    static double limit (double value) noexcept { return rail (value, 0.8, 0.17); }

    // Buttons act when they go on, a Flavour when it changes. A project doesn't save any of them.
    void takePresses (const Settings& now) noexcept
    {
        if (now.bang && ! last.bang)
            bangNext = true;
        if (now.ftFlavour != last.ftFlavour && ! ftHome)
            ftMoves = now.ftFlavour;
        if (now.ebFlavour != last.ebFlavour && ! ebHome)
            ebMoves = now.ebFlavour;
        last = now;
        // A Reset has put the Flavour back to Neutral, but the plugin hasn't been told yet (takeMoves).
        if (ftHome)
            last.ftFlavour = 0;
        if (ebHome)
            last.ebFlavour = 0;
        if (now.ftReset && ! ftResetHeld)
        {
            ftMoves = 0;
            ftHome = true;
            last.ftFlavour = 0;   // going home isn't another change
        }
        if (now.ebReset && ! ebResetHeld)
        {
            ebMoves = 0;
            ebHome = true;
            last.ebFlavour = 0;
        }
        ftResetHeld = now.ftReset;
        ebResetHeld = now.ebReset;
    }

    void showTick() noexcept
    {
        if (std::exchange (bangNext, false))
            degrade.bang();
        const auto& d = degrade.show();
        for (std::size_t k = 0; k < shownCharge.size(); ++k)
        {
            put (shownCharge[k], d.charge[k]);
            put (shownBurst[k], d.burst[k]);
        }
        put (shownState[0], preamps.clipping()[0]);
        put (shownState[1], preamps.clipping()[1]);
        put (shownState[2], d.flash);
        put (shownState[3], d.leakHz);
    }

    void startColumn() noexcept
    {
        columnIn = columnLength;
        lowest = 1.0;
        highest = -1.0;
        least = 1.0;
    }
    // One column of the page's waveform is the lowest and highest sample in 1/60 s.
    void showSample (double value) noexcept
    {
        const auto& d = degrade.show();
        lowest = std::min (lowest, value);
        highest = std::max (highest, value);
        least = std::min (least, d.drop);
        if (--columnIn > 0)
            return;
        const auto k = columnAt.load (std::memory_order_relaxed);
        put (columnLow[k], lowest);
        put (columnHigh[k], highest);
        put (columnPlace[k], d.drift);
        put (columnLeft[k], least);
        columnAt.store ((k + 1) % columns, std::memory_order_release);
        startColumn();
    }

    static void put (std::atomic<float>& shown, double value) noexcept { shown.store (static_cast<float> (value), std::memory_order_relaxed); }
    static void raise (std::atomic<float>& peak, float value) noexcept
    {
        auto now = peak.load (std::memory_order_relaxed);
        while (value > now && ! peak.compare_exchange_weak (now, value, std::memory_order_relaxed)) {}
    }

    std::uint32_t seed;
    double rate = 48000.0, outputStep = 0.004;
    Preamps preamps;
    Degrade degrade;
    Glide output { 1.0, 1.0 };
    int untilTick = 0;
    bool failed = false;

    Settings last;
    bool bangNext = false, ftResetHeld = false, ebResetHeld = false, ftHome = false, ebHome = false;
    int ftMoves = -1, ebMoves = -1;   // the Flavour whose knobs are to be set, or -1

    int columnLength = 800, columnIn = 800;
    double lowest = 1.0, highest = -1.0, least = 1.0;
    Column columnLow {}, columnHigh {}, columnPlace {}, columnLeft {};
    std::atomic<std::size_t> columnAt { 0 };
    std::array<std::atomic<float>, 2> shownPeaks {};
    std::array<std::atomic<float>, 4> shownCharge {}, shownBurst {}, shownState {};
    std::atomic<float> shownRate { 48000.0f };
};
}
