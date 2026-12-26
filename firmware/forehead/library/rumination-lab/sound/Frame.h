#pragma once

// For a small processor, where the whole program is built to be small. RUMINATION_FAST is a function that has to be quick
// all the same; RUMINATION_IN goes straight into whatever calls it. Neither changes what they work out.
#ifndef RUMINATION_FAST
#define RUMINATION_FAST
#endif
#define RUMINATION_IN __attribute__ ((always_inline))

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
