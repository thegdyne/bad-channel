#pragma once

#include "../../library/rumination-lab/sound/Lorenz.h"
#include "Filters.h"
#include <vector>

// A failing tape machine with dying capacitors. Nothing in it is an LFO: everything that moves or goes wrong
// is driven by four Lorenz attractors at different speeds, so faults come in clusters with calm between. The
// tape and the capacitors each have their own switch. With both off, the sound goes through untouched.
namespace capsule
{
struct DegradeSettings
{
    enum class NoiseReduction { off, on, broken };
    bool on = false, tape = true, caps = false, slow = false;
    NoiseReduction noise = NoiseReduction::off;
    // 0 to 1. Damage scales the others: half does what they say, the top pushes each well past its own.
    double drive = 0.15, wear = 0.1, drift = 0.1, dropouts = 0.0, hiss = 0.1, leak = 0.25, bangs = 0.15, damage = 0.5, mix = 1.0;
};

class Degrade
{
public:
    // What the page shows of it.
    struct Shown
    {
        std::array<double, 4> charge {}, burst {};
        double flash = 0.0, leakHz = 20.0;
        double drift = 0.0, drop = 1.0;   // the tape's place, -1 to 1, and how much of the sound is left
    };

    void prepare (double newRate, const DegradeSettings& s, std::uint32_t seed)
    {
        rate = newRate;
        random = seed | 1u;
        tickStep = glideOver (0.015, rate, tickSamples);
        softStep = glideOver (0.002, rate);      // so a bang and its choke start without a click
        onStep = glideOver (0.005, rate);
        slowXStep = stepAt (0.0005, rate);
        slowYStep = stepAt (0.0008, rate);
        fastXStep = stepAt (0.003, rate);
        fastYStep = stepAt (0.004, rate);
        wowStep = stepAt (0.0015, rate);
        flutterStep = stepAt (0.005, rate);
        chokeStep = stepAt (0.00065, rate);
        compStep = stepAt (0.004, rate);
        brokenStep = stepAt (0.0009, rate);
        scrapeStep = 1.0 - std::exp (-2.0 * std::numbers::pi * 120.0 / rate);
        dropStep = 1.0 / (rate * 0.025);
        chargeStep = 48000.0 / rate;
        snagKeep = keepAt (0.9992, rate);
        slowCalm = keepAt (0.92, rate, tickSamples / 128.0);
        fastCalm = keepAt (0.88, rate, tickSamples / 128.0);
        showFall = keepAt (0.97, rate, tickSamples / 128.0);
        // White noise has the same power at any rate, spread wider: this keeps as much of it in what is heard.
        noiseLevel = std::sqrt (rate / 48000.0);
        centre = std::round (rate * 0.01);

        const auto length = static_cast<std::size_t> (rate * 0.04) + 8;
        for (auto& side : sides)
        {
            // The buffers are kept: process() calls this to recover, and must not free or allocate. At the same
            // rate assign() reuses them; only a new rate, from the host's prepare, can grow them.
            auto wet = std::move (side.wet), dry = std::move (side.dry);
            side = Side {};
            side.wet = std::move (wet);
            side.dry = std::move (dry);
            side.wet.assign (length, 0.0);
            side.dry.assign (length, 0.0);
            side.hissHigh.highPass1 (rate, 500.0);
            side.grainLow.lowPass (rate, 900.0, 0.7);
            side.dropLow.lowPass (rate, 1800.0, 0.7);
            side.level.highPass (rate, 24.0, 0.7);
        }
        fryLow = {};
        fryLow.lowPass (rate, 950.0, 0.9);

        // Each starts somewhere of its own on its attractor, so no two copies of the plugin fail together.
        for (auto* l : { &slowChaos, &fastChaos, &wowChaos, &flutterChaos })
        {
            *l = {};
            l->kick (noise(), noise());
            for (int i = 0; i < 16000; ++i)
                l->advance (tickSamples / 48000.0, 4.0);
        }
        stirSlow = stirFast = 0.0;
        slowX = slowY = fastX = fastY = wow = flutter = scrape = snag = 0.0;
        comp = 0.0;
        pump = 1.0;
        bangEnv = bangLevel = bangPhase = 0.0;
        choke = chokeTo = 1.0;
        for (auto& c : charge)
            c = 0.3 + 0.3 * noise();
        dropIn = 0;
        shown = {};

        at = 0;
        onMix = s.on ? 1.0 : 0.0;
        tapeMix = s.tape ? 1.0 : 0.0;
        capsMix = s.caps ? 1.0 : 0.0;
        aim (s);
        for (auto* g : amounts())
            g->jump();
        shape();
        for (auto* g : { &tapeIn, &tapeOut, &hissLevel, &grainLevel, &mix })
            g->jump();
    }

    // Every tickSamples samples.
    void control (const DegradeSettings& s) noexcept
    {
        aim (s);
        for (auto* g : amounts())
            g->tick (tickStep);
        advanceChaos();
        shape();
        shown.flash *= showFall;
        for (auto& b : shown.burst)
            b *= showFall;
        shown.charge = charge;
    }

    // Sets off one capacitor, if they are on.
    void bang() noexcept
    {
        if (on && capsOn)
            fire (next() >> 30, true);
    }

    // `clean` is the preamps' sound. Off, it comes straight back, on time. With the tape on, both it and the dry
    // side of the mix are 10 ms late: that is the tape's, and the host isn't told.
    Stereo tick (Stereo clean) noexcept
    {
        slowX += (slowXTo - slowX) * slowXStep;
        slowY += (slowYTo - slowY) * slowYStep;
        fastX += (fastXTo - fastX) * fastXStep;
        fastY += (fastYTo - fastY) * fastYStep;
        wow += (wowTo - wow) * wowStep;
        flutter += (flutterTo - flutter) * flutterStep;
        mix.tick (softStep);

        onMix += ((on ? 1.0 : 0.0) - onMix) * onStep;
        if (! on && onMix < 0.0005)
        {
            rest();
            // Keep the tape loaded, so switching on never plays something old.
            record (clean, clean);
            return clean;
        }

        tapeMix += ((tapeOn ? 1.0 : 0.0) - tapeMix) * onStep;
        capsMix += ((capsOn ? 1.0 : 0.0) - capsMix) * onStep;
        if (! capsOn && capsMix < 0.0005)
            calmCaps();

        const auto heard = std::max (std::abs (clean.left), std::abs (clean.right));
        chargeUp (heard);
        const auto thump = nextThump() * capsMix;
        const auto hold = 1.0 + (choke - 1.0) * capsMix;

        // Leak: the bass drains away and comes back, and the bias pulls the clipping off centre.
        auto fry = 0.0;
        if (leakAmount > 0.0)
        {
            // The tape drive would turn it up into a steady roar, so it goes in quieter by as much.
            const auto pushed = 1.0 + (std::max (1.0, tapeIn.now * tapeOut.now) - 1.0) * tapeMix;
            fry = fryLow.tick (noise() * noiseLevel * leakAmount * 0.12 * std::max (0.0, fastX + 0.2)) / pushed;
        }
        const auto bias = slowY * leakAmount * 0.9 * capsMix;
        tapeIn.tick (softStep);
        tapeOut.tick (softStep);
        hissLevel.tick (softStep);
        grainLevel.tick (softStep);
        // The choke and the thump come after the drive, so turning Drive up doesn't shrink the bangs.
        const Stereo drained { drain (sides[0], clean.left, fry), drain (sides[1], clean.right, fry * 0.85) };
        const Stereo worn {
            wear (sides[0], tape (sides[0], drained.left, bias) * hold + thump),
            wear (sides[1], tape (sides[1], drained.right, bias * -0.6) * hold + thump * 0.92)
        };
        // What is heard with the tape off.
        const Stereo straight {
            lean (sides[0], drained.left, bias) * hold + thump,
            lean (sides[1], drained.right, bias * -0.6) * hold + thump * 0.92
        };

        // Drift: the tape's place under the head.
        if (driftAmount > 0.65 && std::abs (fastY) > 0.7)
            snag = std::min (1.0, snag + 0.002 * chargeStep);
        else
            snag *= snagKeep;
        scrape += (noise() * noiseLevel - scrape) * scrapeStep;
        const auto moved = (wow * 0.006 + flutter * 0.0006 + scrape * 0.00008 + snag * 0.004) * rate * drift;
        const auto late = std::clamp (centre + moved, 3.0, static_cast<double> (sides[0].wet.size()) - 5.0);
        shown.drift = std::clamp ((late - centre) / (centre * 0.65), -1.0, 1.0) * tapeMix;

        const auto here = at;
        record (worn, clean);
        moveDropouts();
        // The hiss wanders a little with the chaos, and sinks when the tape lifts off the head.
        const auto floor = hissLevel.now * (1.0 + 0.3 * slowX) * (0.4 + 0.6 * shown.drop);
        pumpAlong (heard);
        return { finish (sides[0], here, late, clean.left, straight.left, floor), finish (sides[1], here, late, clean.right, straight.right, floor) };
    }

    const Shown& show() const noexcept { return shown; }

private:
    struct Side
    {
        std::vector<double> wet, dry;
        Biquad leakHigh, level, tapePre, tapePost, wearLow1, wearLow2, wearHigh, hissHigh, hissLow, grainLow, dropLow;
        double drop = 1.0, dropTo = 1.0;
    };

    // How far a fader has gone: half way by 30%, three quarters by 50%. Damage can push it past 1.
    static double feel (double x) noexcept { return x < 1.0 ? x * (2.0 - x) : 1.0 + (x - 1.0) * 0.5; }

    std::uint32_t next() noexcept
    {
        random ^= random << 13;
        random ^= random >> 17;
        random ^= random << 5;
        return random;
    }
    double noise() noexcept { return static_cast<double> (next()) / 2147483648.0 - 1.0; }
    double chance() noexcept { return static_cast<double> (next()) / 4294967296.0; }   // 0 to 1

    void aim (const DegradeSettings& s) noexcept
    {
        on = s.on;
        tapeOn = s.tape;
        capsOn = s.caps;
        noiseReduction = s.noise;
        const auto scale = s.damage < 0.5 ? s.damage * 2.0 : 1.0 + (s.damage - 0.5) * 2.8;
        driveTo.to = std::min (2.8, s.drive * scale);
        wearTo.to = std::min (1.6, s.wear * scale);
        driftTo.to = std::min (1.8, s.drift * scale);
        dropTo.to = std::min (1.5, s.dropouts * scale);
        hissTo.to = std::min (1.8, s.hiss * scale);
        leakTo.to = std::min (1.5, s.leak * scale);
        bangsTo.to = std::min (1.6, s.bangs * scale);
        slow.to = s.slow ? 1.0 : 0.0;
        mix.to = s.mix;
    }

    void advanceChaos() noexcept
    {
        const auto seconds = tickSamples / rate;
        const auto run = [&] (rumination::Lorenz& l, double speed, double stir) {
            l.advance (seconds, speed, std::min (48.0, 28.0 + 14.0 * stir));
            return l.sources();
        };
        const auto s = run (slowChaos, 0.18, stirSlow);
        const auto f = run (fastChaos, 0.85, stirFast);
        slowXTo = static_cast<double> (s[0]);
        slowYTo = static_cast<double> (s[1]);
        fastXTo = static_cast<double> (f[0]);
        fastYTo = static_cast<double> (f[1]);
        wowTo = static_cast<double> (run (wowChaos, 0.9, stirSlow)[0]);
        flutterTo = static_cast<double> (run (flutterChaos, 4.0, stirFast)[0]);
        stirSlow *= slowCalm;
        stirFast *= fastCalm;
    }

    // The filters and levels, from the faders as they are now.
    void shape() noexcept
    {
        const auto drive = feel (driveTo.now), worn = feel (wearTo.now), hiss = feel (hissTo.now);
        driftAmount = driftTo.now;
        drift = feel (driftTo.now);
        dropAmount = dropTo.now;
        drop = feel (dropTo.now);
        bangAmount = bangsTo.now;
        leakAmount = leakTo.now > 0.0001 ? feel (leakTo.now) : 0.0;

        // Up to 26 dB into the tape, 30 at Slow, with most of the extra loudness taken back out. The highs go in
        // hotter and come out cut by the same amount, so they squash first.
        const auto gain = dbToGain (std::min (38.0, drive * (26.0 + 4.0 * slow.now)));
        tapeIn.to = gain;
        tapeOut.to = std::max (0.25, 1.0 / std::sqrt (gain));
        const auto tilt = 8.0 * std::min (1.0, drive);

        const auto top = 18000.0 * std::pow (0.75, slow.now);   // 13.5 kHz at Slow
        const auto wornTop = std::max (1600.0, top * std::pow (2500.0 / top, worn));
        shown.leakHz = 20.0 + std::max (0.0, slowX + 0.5) * leakAmount * 450.0;
        auto skew = 1.0;
        for (auto& side : sides)
        {
            side.tapePre.highShelf (rate, 3000.0, tilt);
            side.tapePost.highShelf (rate, 3000.0, -tilt);
            side.wearLow1.lowPass (rate, wornTop, 0.5412);
            side.wearLow2.lowPass (rate, wornTop, 1.3066);
            side.wearHigh.highPass (rate, 24.0 + worn * 126.0, 0.7);
            side.leakHigh.highPass (rate, shown.leakHz * skew, 0.65);
            side.hissLow.lowPass (rate, std::min (wornTop, 11000.0 - 4000.0 * slow.now), 0.7);   // a worn tape hisses duller
            skew = 1.08;   // the right side's bass goes a little sooner
        }
        // Two noises, as on real tape. The hiss is steady and well under the sound: about -50 dB at 30%, -42 dB at the
        // top. The grain is in the sound itself, so it comes and goes with the notes and is silent without them.
        // Noise reduction takes down the first and can't touch the second.
        using NR = DegradeSettings::NoiseReduction;
        const auto reduced = noiseReduction == NR::on ? 0.35 : noiseReduction == NR::broken ? 1.5 : 1.0;
        const auto amount = std::pow (std::max (0.0, hiss), 1.6);
        hissLevel.to = 0.022 * amount * (1.0 + 0.2 * slow.now) * reduced * noiseLevel;
        grainLevel.to = 1.2 * amount * noiseLevel;
    }

    void rest() noexcept
    {
        onMix = 0.0;
        tapeMix = tapeOn ? 1.0 : 0.0;
        capsMix = capsOn ? 1.0 : 0.0;
        snag = 0.0;
        calmCaps();
        shown.drift = 0.0;
        shown.drop = 1.0;
    }

    void calmCaps() noexcept
    {
        capsMix = capsOn ? 1.0 : 0.0;
        bangEnv = bangLevel = 0.0;
        choke = chokeTo = 1.0;
    }

    void record (Stereo wet, Stereo dry) noexcept
    {
        sides[0].wet[at] = wet.left;
        sides[1].wet[at] = wet.right;
        sides[0].dry[at] = dry.left;
        sides[1].dry[at] = dry.right;
        at = at + 1 == sides[0].wet.size() ? 0 : at + 1;
    }

    // Four capacitors charge from how loud the sound is, each at its own rate, and go off when they are full.
    void chargeUp (double heard) noexcept
    {
        if (! capsOn || bangAmount <= 0.01)
            return;
        static constexpr std::array rates { 0.14, 0.21, 0.09, 0.28 };
        const auto excited = std::max (0.0, std::abs (fastX) - 0.35);
        for (std::size_t k = 0; k < charge.size(); ++k)
        {
            charge[k] += (heard * 0.00018 + excited * 0.00005) * rates[k] * (0.4 + bangAmount * 1.4) * chargeStep;
            if (charge[k] > 1.0)
                fire (static_cast<std::uint32_t> (k), false);
        }
    }

    void fire (std::uint32_t k, bool byHand) noexcept
    {
        // Mostly small, a few huge. By hand, always a good one.
        const auto size = byHand ? 0.65 + 0.35 * chance() : std::min (1.0, std::pow (chance(), 2.2) * 0.95 + 0.15);
        charge[k] = 0.0;
        shown.burst[k] = 1.0;
        shown.flash = std::max (shown.flash, size);
        if (bangLevel < 0.001)
            bangPhase = 0.0;
        bangEnv = std::max (bangEnv, size);
        bangHz = 42.0 + chance() * 78.0;
        bangKeep = std::exp (-6.9 / (rate * (0.1 + 0.3 * size)));   // gone in 100 to 400 ms, big ones last
        chokeTo = std::min (chokeTo, 1.0 - std::min (0.95, 0.35 + size * 0.6));
        // It kicks the chaos too, so others may follow.
        stirFast = std::min (1.0, stirFast + 0.65);
        stirSlow = std::min (1.0, stirSlow + 0.35);
    }

    double nextThump() noexcept
    {
        chokeTo += (1.0 - chokeTo) * chokeStep;
        choke += (chokeTo - choke) * softStep;
        bangEnv *= bangKeep;
        bangLevel += (bangEnv - bangLevel) * softStep;
        if (bangLevel <= 0.0005)
            return 0.0;
        bangPhase += bangHz / rate;
        bangPhase -= std::floor (bangPhase);
        return std::sin (2.0 * std::numbers::pi * bangPhase) * bangLevel * 0.6;
    }

    // The capacitors' leak.
    double drain (Side& side, double in, double fry) noexcept { return in + (side.leakHigh.tick (in) + fry - in) * capsMix; }
    // The capacitors' bias without a tape to push: the sound leans over and squashes on one side.
    double lean (Side& side, double in, double bias) noexcept { return in + (side.level.tick (softClip (in + bias)) - in) * capsMix; }

    double tape (Side& side, double in, double bias) noexcept
    {
        return side.tapePost.tick (softClip (side.tapePre.tick (in) * tapeIn.now + bias)) * tapeOut.now;
    }

    // Always in: it also takes out what Leak's bias leaves behind.
    static double wear (Side& side, double in) noexcept { return side.wearHigh.tick (side.wearLow2.tick (side.wearLow1.tick (in))); }

    void moveDropouts() noexcept
    {
        if (--dropIn <= 0)
        {
            dropIn = static_cast<int> (rate * (0.04 + chance() * 0.16));
            sides[0].dropTo = sides[1].dropTo = 1.0;
            if (dropAmount > 0.02 && std::abs (fastX) > 0.9 - drop * 0.6)
            {
                const auto depth = std::min (0.97, (0.35 + 0.6 * chance()) * (0.6 + 0.4 * drop));
                const auto other = depth * (0.4 + 0.6 * chance());
                const std::size_t first = next() >> 31;   // one side goes further than the other
                sides[first].dropTo = 1.0 - depth;
                sides[1 - first].dropTo = 1.0 - other;
            }
        }
        for (auto& side : sides)
            side.drop += (side.dropTo - side.drop) * dropStep;
        shown.drop = 1.0 - (1.0 - std::min (sides[0].drop, sides[1].drop)) * tapeMix;
    }

    // Noise reduction's level: On pumps a little, Broken plays back with the wrong half and lurches.
    void pumpAlong (double heard) noexcept
    {
        using NR = DegradeSettings::NoiseReduction;
        comp += (heard - comp) * (noiseReduction == NR::broken ? brokenStep : compStep);
        const auto to = noiseReduction == NR::on ? 1.0 / (1.0 + comp * 0.65)
                      : noiseReduction == NR::broken ? 0.45 + std::min (1.6, comp * 2.2)
                                                     : 1.0;
        pump += (to - pump) * softStep;
    }

    // Off the tape: the delay, the dropout (the highs dip further), the grain, the hiss and the noise reduction, then the mix.
    double finish (Side& side, std::size_t here, double late, double clean, double straight, double floor) noexcept
    {
        const auto size = side.wet.size();
        const auto from = static_cast<double> (here + size) - late;
        const auto whole = static_cast<std::size_t> (from);
        const auto& line = side.wet;
        const auto played = between (line[(whole - 1) % size], line[whole % size], line[(whole + 1) % size], line[(whole + 2) % size],
                                     from - static_cast<double> (whole));
        auto wet = (played * side.drop + side.dropLow.tick (played) * (1.0 - side.drop)) * side.drop;
        wet *= std::max (0.0, 1.0 + side.grainLow.tick (noise()) * grainLevel.now);
        wet += side.hissLow.tick (side.hissHigh.tick (noise())) * floor;
        wet *= pump;
        wet = straight + (wet - straight) * tapeMix;
        const auto dry = clean + (side.dry[(here + size - static_cast<std::size_t> (centre)) % size] - clean) * tapeMix;
        const auto degraded = dry + (wet - dry) * mix.now;
        return clean + (degraded - clean) * onMix;
    }

    std::array<Glide*, 8> amounts() noexcept { return { &driveTo, &wearTo, &driftTo, &dropTo, &hissTo, &leakTo, &bangsTo, &slow }; }

    double rate = 48000.0, centre = 480.0, noiseLevel = 1.0;
    double tickStep = 0.04, softStep = 0.01, onStep = 0.004, slowXStep = 0.0005, slowYStep = 0.0008, fastXStep = 0.003, fastYStep = 0.004;
    double wowStep = 0.0015, flutterStep = 0.005, chokeStep = 0.00065, compStep = 0.004, brokenStep = 0.0009;
    double scrapeStep = 0.016, dropStep = 0.0008, chargeStep = 1.0, snagKeep = 0.9992, slowCalm = 0.98, fastCalm = 0.97, showFall = 0.99;

    bool on = false, tapeOn = true, capsOn = false;
    DegradeSettings::NoiseReduction noiseReduction = DegradeSettings::NoiseReduction::off;
    double onMix = 0.0, tapeMix = 1.0, capsMix = 0.0;   // the three switches, faded
    Glide driveTo, wearTo, driftTo, dropTo, hissTo, leakTo, bangsTo, slow;   // the faders, after Damage
    Glide tapeIn, tapeOut, hissLevel, grainLevel, mix;
    double driftAmount = 0.0, drift = 0.0, dropAmount = 0.0, drop = 0.0, bangAmount = 0.0, leakAmount = 0.0;

    rumination::Lorenz slowChaos, fastChaos, wowChaos, flutterChaos;
    double stirSlow = 0.0, stirFast = 0.0;
    double slowXTo = 0.0, slowYTo = 0.0, fastXTo = 0.0, fastYTo = 0.0, wowTo = 0.0, flutterTo = 0.0;
    double slowX = 0.0, slowY = 0.0, fastX = 0.0, fastY = 0.0, wow = 0.0, flutter = 0.0, scrape = 0.0, snag = 0.0;

    std::uint32_t random = 1;
    std::array<double, 4> charge {};
    double bangEnv = 0.0, bangLevel = 0.0, bangPhase = 0.0, bangHz = 65.0, bangKeep = 0.999, choke = 1.0, chokeTo = 1.0;
    double comp = 0.0, pump = 1.0;
    int dropIn = 0;

    std::array<Side, 2> sides;
    Biquad fryLow;
    std::size_t at = 0;
    Shown shown;
};
}
