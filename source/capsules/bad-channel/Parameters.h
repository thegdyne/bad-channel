#pragma once

#include "../../params/Params.h"

// Bad Channel's parameters: every control on the page (ui/index.html). Most are the sketch's, with its ids, ranges
// and CCs (handoff/sketch.html). Added since: FINE, the Tape and Caps switches, Degrade's presets and Reset, and Input and Mute. A percentage is 0 to 100 here and 0 to 1 on the page,
// which the plugin doesn't see: they exchange positions.
namespace capsule::param
{
inline constexpr params::FloatParameter ftTrim { "ft_trim", "4-Track Trim", 0.0f, 40.0f, 14.0f, 1.0f, "dB", 1 };
inline constexpr params::FloatParameter ftLow { "ft_low", "4-Track Low", -10.0f, 10.0f, 0.0f, 1.0f, "dB", 1 };
inline constexpr params::FloatParameter ftMid { "ft_mid", "4-Track Mid", -12.0f, 12.0f, 0.0f, 1.0f, "dB", 1 };
inline constexpr params::FloatParameter ftMidFreq { "ft_mid_freq", "4-Track Mid Freq", 250.0f, 5000.0f, 1000.0f, 0.3f, "Hz", 1 };
inline constexpr params::FloatParameter ftHigh { "ft_high", "4-Track High", -10.0f, 10.0f, 0.0f, 1.0f, "dB", 1 };
inline constexpr params::FloatParameter ftLevel { "ft_level", "4-Track Level", -40.0f, 12.0f, 0.0f, 1.0f, "dB", 1 };

inline constexpr params::FloatParameter ebTrim { "eb_trim", "8-Bus Trim", 0.0f, 40.0f, 14.0f, 1.0f, "dB", 1 };
inline constexpr params::FloatParameter ebLow { "eb_low", "8-Bus Low", -15.0f, 15.0f, 0.0f, 1.0f, "dB", 1 };
inline constexpr params::FloatParameter ebLoMid { "eb_lomid", "8-Bus Lo Mid", -15.0f, 15.0f, 0.0f, 1.0f, "dB", 1 };
inline constexpr params::FloatParameter ebLoMidFreq { "eb_lomid_freq", "8-Bus Lo Mid Freq", 45.0f, 3000.0f, 300.0f, 0.33f, "Hz", 1 };
inline constexpr params::FloatParameter ebHiMid { "eb_himid", "8-Bus Hi Mid", -15.0f, 15.0f, 0.0f, 1.0f, "dB", 1 };
inline constexpr params::FloatParameter ebHiMidFreq { "eb_himid_freq", "8-Bus Hi Mid Freq", 500.0f, 18000.0f, 3000.0f, 0.33f, "Hz", 1 };
inline constexpr params::FloatParameter ebHiMidWidth { "eb_himid_width", "8-Bus Hi Mid Width", 0.083f, 3.0f, 2.0f, 0.5f, "oct", 1 };
inline constexpr params::FloatParameter ebHigh { "eb_high", "8-Bus High", -15.0f, 15.0f, 0.0f, 1.0f, "dB", 1 };

inline constexpr params::FloatParameter tapeDrive { "tape_drive", "Tape Drive", 0.0f, 100.0f, 15.0f, 1.0f, "%", 1 };
inline constexpr params::FloatParameter tapeWear { "tape_wear", "Tape Wear", 0.0f, 100.0f, 10.0f, 1.0f, "%", 1 };
inline constexpr params::FloatParameter tapeDrift { "tape_drift", "Tape Drift", 0.0f, 100.0f, 10.0f, 1.0f, "%", 1 };
inline constexpr params::FloatParameter tapeDropout { "tape_dropout", "Tape Dropouts", 0.0f, 100.0f, 0.0f, 1.0f, "%", 1 };
inline constexpr params::FloatParameter tapeHiss { "tape_hiss", "Tape Hiss", 0.0f, 100.0f, 10.0f, 1.0f, "%", 1 };
inline constexpr params::FloatParameter capLeak { "cap_leak", "Cap Leak", 0.0f, 100.0f, 25.0f, 1.0f, "%", 1 };
inline constexpr params::FloatParameter capBangs { "cap_bangs", "Cap Bangs", 0.0f, 100.0f, 15.0f, 1.0f, "%", 1 };
inline constexpr params::FloatParameter damage { "damage", "Damage", 0.0f, 100.0f, 50.0f, 1.0f, "%", 1 };
inline constexpr params::FloatParameter mix { "mix", "Degrade Mix", 0.0f, 100.0f, 100.0f, 1.0f, "%", 1 };
inline constexpr params::FloatParameter output { "output", "Output", -24.0f, 12.0f, 0.0f, 1.0f, "dB", 1 };
// The library's input stage. Added after 0.1.0, so its version hint is 2.
inline constexpr params::FloatParameter input { "input_level", "Input", -24.0f, 12.0f, 0.0f, 1.0f, "dB", 2 };

inline constexpr params::SteppedParameter preamp { "preamp", "Preamp", { "4-Track", "8-Bus", "4 > 8" }, 3, 0, 1 };
inline constexpr params::SteppedParameter noiseRed { "noise_red", "Noise Reduction", { "Off", "On", "Broken" }, 3, 0, 1 };
inline constexpr params::SteppedParameter tapeSpeed { "tape_speed", "Tape Speed", { "Slow", "Fast" }, 2, 1, 1 };
inline constexpr params::SteppedParameter ftFlavour { "ft_flavor", "4-Track Flavour", { "Neutral", "Warm", "Scoop", "Fizz" }, 4, 0, 1 };
inline constexpr params::SteppedParameter ebFlavour { "eb_flavor", "8-Bus Flavour", { "Neutral", "Punch", "Scoop", "Crisp" }, 4, 0, 1 };

// Degrade's presets.
inline constexpr params::SteppedParameter degradeFlavour { "deg_flavor", "Degrade Preset", { "Minimal", "Old Tape", "Bad Caps", "Wrecked" }, 4, 0, 1 };

inline constexpr params::BoolParameter ebLowCut { "eb_lowcut", "8-Bus Low Cut", false, 1 };
inline constexpr params::BoolParameter ebEqIn { "eb_eq_in", "8-Bus EQ In", true, 1 };
inline constexpr params::BoolParameter degrade { "degrade", "Degrade", false, 1 };
inline constexpr params::BoolParameter tapeOn { "tape_on", "Tape", true, 1 };
inline constexpr params::BoolParameter capsOn { "caps_on", "Caps", false, 1 };
inline constexpr params::BoolParameter bang { "bang", "Bang", false, 1 };
inline constexpr params::BoolParameter ftReset { "ft_reset", "4-Track Reset", false, 1 };
inline constexpr params::BoolParameter ebReset { "eb_reset", "8-Bus Reset", false, 1 };
inline constexpr params::BoolParameter degradeReset { "deg_reset", "Degrade Reset", false, 1 };
// Held: CCs move knobs finely, as Shift does a drag.
inline constexpr params::BoolParameter fine { "fine", "Fine", false, 1 };
inline constexpr params::BoolParameter inputMute { "input_mute", "Input Mute", false, 2 };

// Host parameter order: floats, then stepped, then bools.
inline constexpr std::array floats {
    &ftTrim, &ftLow, &ftMid, &ftMidFreq, &ftHigh, &ftLevel,
    &ebTrim, &ebLow, &ebLoMid, &ebLoMidFreq, &ebHiMid, &ebHiMidFreq, &ebHiMidWidth, &ebHigh,
    &tapeDrive, &tapeWear, &tapeDrift, &tapeDropout, &tapeHiss, &capLeak, &capBangs, &damage, &mix, &output, &input
};
inline constexpr std::array stepped { &preamp, &noiseRed, &tapeSpeed, &ftFlavour, &ebFlavour, &degradeFlavour };
inline constexpr std::array bools { &ebLowCut, &ebEqIn, &degrade, &tapeOn, &capsOn, &bang, &ftReset, &ebReset, &degradeReset, &fine, &inputMute };
}
