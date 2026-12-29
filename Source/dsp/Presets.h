// Factory presets. JUCE-free. The first one is the start-up sound.
#pragma once
#include <vector>
#include "Params.h"

namespace plug
{

struct Preset
{
    const char* name;
    double rate, depth, tone;
    int stereo;
};

inline const std::vector<Preset>& factoryPresets()
{
    // clang-format off
    static const std::vector<Preset> p {
        //                  rate depth tone stereo      LFO
        { "Slow Blue",       0.3,  6.0, 5.0, 1 },    // 0.9 Hz
        { "Clean Shimmer",   0.8,  4.0, 6.0, 1 },    // 1.4 Hz
        { "Wide and Deep",   0.0, 10.0, 5.0, 1 },    // 0.6 Hz
        { "Rotary Slow",     0.2,  9.0, 4.0, 1 },    // 0.8 Hz, as a slow rotary speaker
        { "Rotary Fast",     6.0,  4.5, 4.0, 1 },    // 6.4 Hz, as a fast one
        { "Funk Flicker",    2.5,  3.0, 6.0, 1 },    // 3 Hz
        { "Wet and Dry",     0.5,  7.0, 5.0, 0 },    // 1.1 Hz
        { "Dark Water",      0.1,  8.0, 3.0, 1 },    // 0.7 Hz
        { "Seasick",        10.0, 10.0, 5.0, 1 },    // 10.8 Hz
    };
    // clang-format on
    return p;
}
// Puts a preset into a set of values; global parameters stay as they are.
inline void applyPreset (const Preset& p, ParamValues& v)
{
    v[pRate] = p.rate;
    v[pDepth] = p.depth;
    v[pTone] = p.tone;
    v[pOut2] = p.stereo;
}

} // namespace plug
