// Bad Channel's own tests: gain staging, that it can't blow up or get stuck, and what the buttons move. How it
// should sound is judged by ear, against handoff/sketch.html. Run them with ./Tests "[capsule]".

#include <Capsule.h>
#include <algorithm>
#include <array>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <limits>
#include <memory>
#include <numbers>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace
{
using Which = capsule::PreampSettings::Which;
constexpr std::array everyPreamp { Which::fourTrack, Which::eightBus, Which::series };

struct Heard
{
    float peak = 0.0f;
    double level = 0.0;   // RMS, of the left
    bool sane = true;
};

struct Rig
{
    std::unique_ptr<capsule::Capsule> capsule;
    capsule::Settings settings;
    double rate;
    double turn = 0.0;

    Rig (const capsule::Settings& s, double sampleRate = 48000.0, std::uint32_t seed = 1234)
        : capsule (std::make_unique<capsule::Capsule> (seed)), settings (s), rate (sampleRate)
    {
        capsule->prepare (rate, settings);
    }

    // A tone this loud, in blocks of `block`.
    Heard play (double seconds, double level, double hz = 220.0, std::size_t block = 64, std::vector<float>* keep = nullptr)
    {
        Heard heard;
        auto sum = 0.0;
        const auto total = static_cast<std::size_t> (seconds * rate);
        std::vector<float> left (block), right (block);
        for (std::size_t done = 0; done < total;)
        {
            const auto count = std::min (block, total - done);
            for (std::size_t i = 0; i < count; ++i)
            {
                left[i] = right[i] = static_cast<float> (level * std::sin (2.0 * std::numbers::pi * turn));
                turn += hz / rate;
                turn -= std::floor (turn);
            }
            capsule->process (left.data(), right.data(), static_cast<int> (count), settings);
            for (std::size_t i = 0; i < count; ++i)
            {
                heard.sane = heard.sane && capsule::isSane (static_cast<double> (left[i])) && capsule::isSane (static_cast<double> (right[i]));
                heard.peak = std::max ({ heard.peak, std::abs (left[i]), std::abs (right[i]) });
                sum += static_cast<double> (left[i]) * static_cast<double> (left[i]);
                if (keep != nullptr)
                    keep->push_back (left[i]);
            }
            done += count;
        }
        heard.level = std::sqrt (sum / static_cast<double> (total));
        return heard;
    }
};

capsule::Settings with (Which which, double trim)
{
    capsule::Settings s;
    s.preamps.which = which;
    s.preamps.ftTrim = s.preamps.ebTrim = trim;
    return s;
}

double decibels (double a, double b) { return 20.0 * std::log10 (a / b); }

// Everything in Degrade at the top.
capsule::Settings ruined()
{
    auto s = with (Which::series, 40.0);
    auto& d = s.degrade;
    d.on = d.slow = d.tape = d.caps = true;
    d.drive = d.wear = d.drift = d.dropouts = d.hiss = d.leak = d.bangs = d.damage = d.mix = 1.0;
    d.noise = capsule::DegradeSettings::NoiseReduction::broken;
    s.outputDb = 12.0;
    return s;
}
}

TEST_CASE ("The same Trim is as loud on either preamp", "[capsule]")
{
    for (const auto trim : { 0.0, 14.0, 30.0, 40.0 })
    {
        CAPTURE (trim);
        std::array<double, 3> levels {};
        for (std::size_t i = 0; i < everyPreamp.size(); ++i)
        {
            Rig rig { with (everyPreamp[i], trim) };
            rig.play (0.2, 0.25);
            levels[i] = rig.play (0.5, 0.25).level;
        }
        CHECK (std::abs (decibels (levels[1], levels[0])) < 3.0);
        CHECK (std::abs (decibels (levels[2], levels[0])) < 3.5);
    }
}

TEST_CASE ("At 14 dB the 8-bus is still clean, and the 4-track isn't", "[capsule]")
{
    const auto clipping = [] (Which which) {
        Rig rig { with (which, 14.0) };
        rig.play (0.5, 0.35);
        std::array<float, 2> shown {};
        rig.capsule->live ([&] (const char* name, std::span<const float> values) {
            if (std::string (name) == "state")
                shown = { values[0], values[1] };
        });
        return shown;
    };
    CHECK (clipping (Which::fourTrack)[0] > 0.1f);
    CHECK (clipping (Which::eightBus)[1] < 0.001f);
}

TEST_CASE ("A flat EQ is the same in or out", "[capsule]")
{
    auto settings = with (Which::eightBus, 30.0);
    std::vector<float> in, out;
    Rig first { settings };
    first.play (0.3, 0.5, 220.0, 64, &in);
    settings.preamps.ebEqIn = false;
    Rig second { settings };
    second.play (0.3, 0.5, 220.0, 64, &out);
    auto furthest = 0.0f;
    for (std::size_t i = 0; i < in.size(); ++i)
        furthest = std::max (furthest, std::abs (in[i] - out[i]));
    CHECK (furthest < 0.0001f);
}

TEST_CASE ("The 4-track's Level turns it down, even right down", "[capsule]")
{
    auto settings = with (Which::fourTrack, 32.0);
    const auto full = Rig { settings }.play (0.5, 0.4).level;
    settings.preamps.ftLevel = -40.0;
    const auto down = Rig { settings }.play (0.5, 0.4).level;
    CHECK (decibels (down, full) < -30.0);
}

TEST_CASE ("The output never passes its ceiling, whatever comes in, at any sample rate", "[capsule]")
{
    for (const auto rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        CAPTURE (rate);
        Rig rig { ruined(), rate };
        const auto heard = rig.play (3.0, 4.0, 90.0);
        CHECK (heard.sane);
        CHECK (heard.peak <= 0.971f);
        CHECK (heard.level > 0.001);
    }
}

TEST_CASE ("A bad sample from the host doesn't stay in it", "[capsule]")
{
    Rig rig { ruined() };
    std::array<float, 64> left {}, right {};
    left.fill (std::numeric_limits<float>::infinity());
    right.fill (std::numeric_limits<float>::quiet_NaN());
    rig.capsule->process (left.data(), right.data(), 64, rig.settings);
    const auto heard = rig.play (0.5, 0.3);
    CHECK (heard.sane);
    CHECK (heard.level > 0.001);
}

TEST_CASE ("However broken, the sound comes back when Degrade goes off", "[capsule]")
{
    auto settings = ruined();
    settings.outputDb = 0.0;
    Rig rig { settings };
    rig.play (5.0, 0.4);
    rig.settings.degrade.on = false;
    rig.play (0.5, 0.4);
    const auto after = rig.play (0.5, 0.4).level;
    settings.degrade.on = false;
    Rig fresh { settings };
    fresh.play (0.5, 0.4);
    CHECK (std::abs (decibels (after, fresh.play (0.5, 0.4).level)) < 0.1);
}

TEST_CASE ("Bang goes off with Degrade on, and not with it off", "[capsule]")
{
    auto settings = with (Which::fourTrack, 14.0);
    auto& d = settings.degrade;
    d.drive = d.wear = d.drift = d.dropouts = d.hiss = d.leak = d.bangs = 0.0;
    d.caps = true;
    for (const auto on : { false, true })
    {
        CAPTURE (on);
        d.on = on;
        Rig rig { settings };
        rig.play (0.1, 0.0);
        rig.settings.bang = true;
        const auto heard = rig.play (0.2, 0.0);
        CHECK ((heard.peak > 0.2f) == on);
        rig.settings.bang = false;
        rig.play (1.0, 0.0);
        CHECK (rig.play (0.1, 0.0).peak < 0.001f);
    }
}

TEST_CASE ("The hiss stays well under the sound, even at the top", "[capsule]")
{
    auto settings = with (Which::fourTrack, 14.0);
    auto& d = settings.degrade;
    d.on = true;
    d.drive = d.wear = d.drift = d.dropouts = 0.0;
    const auto floorAt = [&] (double hiss) {
        d.hiss = hiss;
        return 20.0 * std::log10 (std::max (1.0e-9, Rig { settings }.play (2.0, 0.0).level));
    };
    const auto third = floorAt (0.3), full = floorAt (1.0);
    CHECK (floorAt (0.0) < -120.0);
    CHECK (third > -60.0);
    CHECK (third < -46.0);
    CHECK (full > third + 4.0);
    CHECK (full < -36.0);
}

TEST_CASE ("With Tape and Caps both off, Degrade does nothing and adds no lateness", "[capsule]")
{
    auto settings = ruined();
    settings.degrade.tape = settings.degrade.caps = false;
    std::vector<float> on, off;
    Rig { settings }.play (0.5, 0.3, 220.0, 64, &on);
    settings.degrade.on = false;
    Rig { settings }.play (0.5, 0.3, 220.0, 64, &off);
    auto furthest = 0.0f;
    for (std::size_t i = 0; i < on.size(); ++i)
        furthest = std::max (furthest, std::abs (on[i] - off[i]));
    CHECK (furthest < 0.00001f);
}

TEST_CASE ("Bang needs Caps on, and works with Tape off", "[capsule]")
{
    auto settings = with (Which::fourTrack, 14.0);
    auto& d = settings.degrade;
    d.on = true;
    d.tape = false;
    d.leak = d.bangs = 0.0;
    for (const auto on : { false, true })
    {
        CAPTURE (on);
        d.caps = on;
        Rig rig { settings };
        rig.play (0.1, 0.0);
        rig.settings.bang = true;
        CHECK ((rig.play (0.2, 0.0).peak > 0.2f) == on);
    }
}

TEST_CASE ("The first Degrade preset is how the plugin starts", "[capsule]")
{
    std::size_t i = 0;
    for (const auto* knob : capsule::degradeKnobs)
        CHECK (std::abs (capsule::degradeFlavours[i++] - knob->defaultValue) < 0.001f);
    for (const auto* step : capsule::degradeSteps)
        CHECK (std::lround (capsule::degradeFlavours[i++]) == step->defaultIndex);
    for (const auto* button : capsule::degradeSwitches)
        CHECK ((capsule::degradeFlavours[i++] > 0.5f) == button->defaultValue);
    CHECK (i == capsule::degradeRow);
}

TEST_CASE ("The host's buffer size doesn't change the sound", "[capsule]")
{
    auto settings = ruined();
    std::vector<float> shorter, longer;
    Rig { settings }.play (1.0, 0.3, 220.0, 17, &shorter);
    Rig { settings }.play (1.0, 0.3, 220.0, 1024, &longer);
    REQUIRE (shorter.size() == longer.size());
    auto furthest = 0.0f;
    for (std::size_t i = 0; i < shorter.size(); ++i)
        furthest = std::max (furthest, std::abs (shorter[i] - longer[i]));
    CHECK (furthest < 0.00001f);
}

TEST_CASE ("Two copies of the plugin don't fail together", "[capsule]")
{
    std::vector<float> one, other;
    Rig { ruined(), 48000.0, 1 }.play (1.0, 0.3, 220.0, 64, &one);
    Rig { ruined(), 48000.0, 2 }.play (1.0, 0.3, 220.0, 64, &other);
    auto furthest = 0.0f;
    for (std::size_t i = 0; i < one.size(); ++i)
        furthest = std::max (furthest, std::abs (one[i] - other[i]));
    CHECK (furthest > 0.05f);
}

TEST_CASE ("A Flavour sets its preamp's knobs once, and Reset puts them back", "[capsule]")
{
    Rig rig { capsule::Settings {} };
    using Moves = std::vector<std::pair<std::string, float>>;
    const auto moves = [&] {
        rig.play (0.01, 0.0);
        Moves made;
        rig.capsule->takeMoves ([&] (const auto& parameter, float value) { made.emplace_back (parameter.id, value); });
        return made;
    };
    CHECK (moves().empty());

    rig.settings.ftFlavour = 1;   // Warm
    const auto warm = moves();
    REQUIRE (warm.size() == 6);
    CHECK (warm[0] == std::pair<std::string, float> { "ft_trim", 22.0f });
    CHECK (moves().empty());

    rig.settings.ebFlavour = 1;   // Punch, with its two buttons
    const auto punch = moves();
    REQUIRE (punch.size() == 10);
    CHECK (punch[8] == std::pair<std::string, float> { "eb_lowcut", 1.0f });

    rig.settings.degradeFlavour = 3;   // Wrecked
    const auto wrecked = moves();
    REQUIRE (wrecked.size() == 12);
    CHECK (wrecked[0] == std::pair<std::string, float> { "tape_drive", 60.0f });
    CHECK (wrecked[11] == std::pair<std::string, float> { "caps_on", 1.0f });

    rig.settings.ftReset = true;
    const auto home = moves();
    REQUIRE (home.size() == 7);
    CHECK (home[0] == std::pair<std::string, float> { "ft_trim", 14.0f });
    CHECK (home[6] == std::pair<std::string, float> { "ft_flavor", 0.0f });
    rig.settings.ftFlavour = 0;   // as the plugin then sets it
    rig.settings.ftReset = false;
    CHECK (moves().empty());
}

TEST_CASE ("Input sets how hard the preamp is driven, and Mute silences it", "[capsule]")
{
    auto settings = with (Which::eightBus, 0.0);
    const auto asItCame = Rig { settings }.play (0.5, 0.05).level;
    settings.inputDb = 12.0;
    const auto louder = Rig { settings }.play (0.5, 0.05).level;
    CHECK (std::abs (decibels (louder, asItCame) - 12.0) < 0.5);

    Rig rig { settings };
    rig.play (0.5, 0.05);
    rig.settings.muted = true;
    rig.play (0.5, 0.05);
    CHECK (rig.play (0.1, 0.05).peak < 0.001f);
    rig.settings.muted = false;
    rig.play (0.5, 0.05);
    CHECK (std::abs (decibels (rig.play (0.5, 0.05).level, louder)) < 0.5);
}
