#pragma once

#include "Filters.h"

// The two preamps, modelled by ear: a cassette 4-track's small, crunchy channel and a big 8-bus desk's open
// one. On its own, either has the same Trim and comes out as loud at the same setting (with the EQ flat, for
// a sound peaking at `nominal`). What differs is how soon and how hard they clip.
namespace capsule
{
struct PreampSettings
{
    enum class Which { fourTrack, eightBus, series };   // series: the 4-track into the 8-bus
    Which which = Which::fourTrack;
    double ftTrim = 14.0, ftLow = 0.0, ftMid = 0.0, ftMidFreq = 1000.0, ftHigh = 0.0, ftLevel = 0.0;
    double ebTrim = 14.0, ebLow = 0.0, ebLoMid = 0.0, ebLoMidFreq = 300.0, ebHiMid = 0.0, ebHiMidFreq = 3000.0, ebHiMidWidth = 2.0, ebHigh = 0.0;
    bool ebLowCut = false, ebEqIn = true;
};

class Preamps
{
public:
    void prepare (double newRate, const PreampSettings& settings) noexcept
    {
        rate = newRate;
        tickStep = glideOver (0.015, rate, tickSamples);
        gainStep = glideOver (0.005, rate);
        clipFall = keepAt (0.97, rate, tickSamples / 128.0);
        for (auto& side : sides)
        {
            side = Side {};
            for (auto* stage : { &side.ftFirst, &side.ftSecond, &side.ebFirst, &side.ebSecond })
                stage->prepare (rate);
            side.ftHighPass.highPass (rate, 42.0, 0.707);
            side.ftLowPass.lowPass (rate, 14000.0, 0.707);
            side.ebCut1.highPass1 (rate, 75.0);   // these two are 18 dB per octave together
            side.ebCut2.highPass (rate, 75.0, 1.0);
        }
        aim (settings);
        for (auto* g : eqs())
            g->jump();
        for (auto* g : gains())
            g->jump();
        shape();
        clipped = {};
        loudest = {};
    }

    // Every tickSamples samples.
    void control (const PreampSettings& settings) noexcept
    {
        aim (settings);
        for (auto* g : eqs())
            g->tick (tickStep);
        shape();
        clipped[0] = std::max (clipped[0] * clipFall, lost (loudest[0], ftClip1));
        clipped[1] = std::max (clipped[1] * clipFall, lost (loudest[1], ebClip1));
        loudest = {};
    }

    Stereo tick (Stereo in) noexcept
    {
        for (auto* g : gains())
            g->tick (gainStep);
        const auto useFt = onlyFt.now + series.now > 0.001, useEb = onlyEb.now + series.now > 0.001;
        return { run (sides[0], in.left, useFt, useEb), run (sides[1], in.right, useFt, useEb) };
    }

    // How much of the peaks each preamp's first stage is clipping off, 0 to 1: the 4-track, the 8-bus.
    const std::array<double, 2>& clipping() const noexcept { return clipped; }

private:
    static constexpr double nominal = 0.25;                 // -12 dB
    static constexpr double ftIn = 0.55;
    static constexpr double ebIn = ftIn * 0.3162;           // 10 dB more headroom than the 4-track
    static constexpr double link = 3.2;                     // how hot the 4-track feeds the 8-bus in series

    struct Side
    {
        Oversampled ftFirst, ftSecond, ebFirst, ebSecond;
        Biquad ftLow, ftMid, ftHigh, ftLowPass, ftHighPass;
        Biquad ebCut1, ebCut2, ebLow, ebLoMid, ebHiMid, ebHigh;
    };

    // Lopsided, for even harmonics. The lopsided part levels off, so the negative half never folds over.
    static double ftClip1 (double x) noexcept { return softClip (x + 0.14 * x * x / (1.0 + 0.25 * std::abs (x))); }
    static double ftClip2 (double x) noexcept { return softClip (x - 0.06 * x * x / (1.0 + 0.25 * std::abs (x))); }
    // Clean, then the rail. The EQ has a softer one, higher up, which a flat EQ never reaches.
    static double ebClip1 (double x) noexcept { return rail (x, 0.7, 0.3); }
    static double ebClip2 (double x) noexcept { return rail (x, 0.9, 0.6); }

    static double makeUp (double trimDb) noexcept { return 1.0 / (1.0 + std::sqrt (std::max (0.0, trimDb)) * 0.28); }
    // What the 4-track puts out for `nominal`, before its make-up.
    static double ftNominal (double trimDb) noexcept { return ftClip2 (ftClip1 (ftIn * dbToGain (trimDb) * nominal) * 1.15) * 0.9; }

    template <typename Curve>
    static double lost (double peak, Curve&& curve) noexcept
    {
        return std::abs (peak) > 0.02 ? std::max (0.0, 1.0 - std::abs (curve (peak) / peak)) : 0.0;
    }

    void aim (const PreampSettings& s) noexcept
    {
        using Which = PreampSettings::Which;
        onlyFt.to = s.which == Which::fourTrack ? 1.0 : 0.0;
        onlyEb.to = s.which == Which::eightBus ? 1.0 : 0.0;
        series.to = s.which == Which::series ? 1.0 : 0.0;

        const auto ftGain = dbToGain (s.ftTrim), ebGain = dbToGain (s.ebTrim);
        ftDrive.to = ftIn * ftGain;
        ftLevel.to = dbToGain (s.ftLevel) * 1.15;
        ftOut.to = makeUp (s.ftTrim) * 0.9;
        ebDrive.to = ebIn * ebGain;
        // The 8-bus alone is as loud as the 4-track would be at this Trim. In series the two are as loud as the
        // 4-track alone, however hard the 8-bus is hit. 4-Track Level is left out, so it still works.
        ebOut.to = ftNominal (s.ebTrim) * makeUp (s.ebTrim) / ebClip1 (ebIn * ebGain * nominal);
        const auto linked = ftNominal (s.ftTrim);
        seriesOut.to = linked * makeUp (s.ftTrim) / ebClip1 (ebIn * ebGain * link * linked);

        lowCut.to = s.ebLowCut ? 1.0 : 0.0;
        eqIn.to = s.ebEqIn ? 1.0 : 0.0;

        low4.to = s.ftLow;
        mid4.to = s.ftMid;
        mid4Hz.to = std::log (s.ftMidFreq);
        high4.to = s.ftHigh;
        low8.to = s.ebLow;
        loMid8.to = s.ebLoMid;
        loMid8Hz.to = std::log (s.ebLoMidFreq);
        hiMid8.to = s.ebHiMid;
        hiMid8Hz.to = std::log (s.ebHiMidFreq);
        hiMid8Width.to = s.ebHiMidWidth;
        high8.to = s.ebHigh;
    }

    void shape() noexcept
    {
        const auto hiMidQ = 1.0 / (2.0 * std::sinh (0.5 * std::numbers::ln2 * hiMid8Width.now));   // octaves to Q
        for (auto& side : sides)
        {
            side.ftLow.lowShelf (rate, 100.0, low4.now);
            side.ftMid.peak (rate, std::exp (mid4Hz.now), mid4.now, 0.85);
            side.ftHigh.highShelf (rate, 10000.0, high4.now);
            side.ebLow.lowShelf (rate, 80.0, low8.now);
            side.ebLoMid.peak (rate, std::exp (loMid8Hz.now), loMid8.now, 0.67);
            side.ebHiMid.peak (rate, std::exp (hiMid8Hz.now), hiMid8.now, hiMidQ);
            side.ebHigh.highShelf (rate, 12000.0, high8.now);
        }
    }

    double run (Side& side, double in, bool useFt, bool useEb) noexcept
    {
        auto ft = 0.0, eb = 0.0;
        if (useFt)
        {
            const auto driven = in * ftDrive.now;
            keepLoudest (loudest[0], driven);
            ft = side.ftFirst.tick (driven, ftClip1);
            ft = side.ftHighPass.tick (side.ftLowPass.tick (side.ftHigh.tick (side.ftMid.tick (side.ftLow.tick (ft)))));
            ft = side.ftSecond.tick (ft * ftLevel.now, ftClip2);
        }
        if (useEb)
        {
            const auto from = in * (1.0 - series.now) + ft * 0.9 * link * series.now;   // before the 4-track's make-up
            const auto cut = side.ebCut2.tick (side.ebCut1.tick (from));
            const auto driven = (from + (cut - from) * lowCut.now) * ebDrive.now;
            keepLoudest (loudest[1], driven);
            eb = side.ebFirst.tick (driven, ebClip1);
            const auto shaped = side.ebHigh.tick (side.ebHiMid.tick (side.ebLoMid.tick (side.ebLow.tick (eb))));
            eb = side.ebSecond.tick (eb + (shaped - eb) * eqIn.now, ebClip2);
            eb *= ebOut.now + (seriesOut.now - ebOut.now) * series.now;
        }
        return ft * ftOut.now * onlyFt.now + eb * (onlyEb.now + series.now);
    }

    static void keepLoudest (double& most, double value) noexcept
    {
        if (std::abs (value) > std::abs (most))
            most = value;
    }

    std::array<Glide*, 11> eqs() noexcept { return { &low4, &mid4, &mid4Hz, &high4, &low8, &loMid8, &loMid8Hz, &hiMid8, &hiMid8Hz, &hiMid8Width, &high8 }; }
    std::array<Glide*, 11> gains() noexcept { return { &onlyFt, &onlyEb, &series, &ftDrive, &ftLevel, &ftOut, &ebDrive, &ebOut, &seriesOut, &lowCut, &eqIn }; }

    double rate = 48000.0, tickStep = 0.04, gainStep = 0.004, clipFall = 0.99;
    std::array<Side, 2> sides;
    Glide onlyFt, onlyEb, series, ftDrive, ftLevel, ftOut, ebDrive, ebOut, seriesOut, lowCut, eqIn;
    Glide low4, mid4, mid4Hz, high4, low8, loMid8, loMid8Hz, hiMid8, hiMid8Hz, hiMid8Width, high8;
    std::array<double, 2> clipped {}, loudest {};
};
}
