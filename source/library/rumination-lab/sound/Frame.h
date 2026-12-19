#pragma once

#include <cmath>

// Shared by the sound blocks in this folder.
namespace rumination
{
// One stereo sample.
struct Frame
{
    float left = 0.0f, right = 0.0f;
};

// A smoothing or filter coefficient given at 48 kHz, for another rate.
inline float at48k (float coefficient, double rate) noexcept
{
    return static_cast<float> (1.0 - std::pow (1.0 - static_cast<double> (coefficient), 48000.0 / rate));
}
}
