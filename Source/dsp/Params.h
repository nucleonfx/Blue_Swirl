// The one parameter table. Host parameters, engine, panel and tests are driven by it. JUCE-free.
// IDs are permanent once a plugin has shipped. New parameters go at the end with since = 2 or higher.
// `preset`: stored in presets (it changes the sound); others are global.
#pragma once
#include <cstring>

namespace plug
{

enum ParamId
{
    pRate,
    pDepth,
    pTone,
    pOut2,
    pInput,
    pOutput,
    pMono,
    pBypass,
    kNumParams
};
enum class Kind
{
    Float,
    Choice,
    Bool
};
struct ParamDef
{
    ParamId index;
    const char* id;
    const char* name;
    Kind kind;
    double lo, hi, def;
    const char* unit;
    const char* choices;
    bool preset;
    int since = 1;
};

// clang-format off
inline constexpr ParamDef kParams[kNumParams] = {
    { pRate,   "rate",   "Rate",   Kind::Float,    0, 10, 0.3, "", "", true },
    { pDepth,  "depth",  "Depth",  Kind::Float,    0, 10, 6, "", "", true },
    { pTone,   "tone",   "Tone",   Kind::Float,    0, 10, 5, "", "", true },
    { pOut2,   "out2",   "Out 2",  Kind::Choice,   0,  1, 1, "", "Direct|Stereo", true },
    { pInput,  "input",  "Input",  Kind::Float,  -24, 24, 0, "dB", "", false },
    { pOutput, "output", "Output", Kind::Float,  -24, 24, 0, "dB", "", false },
    { pMono,   "mono",   "Mono",   Kind::Bool,     0,  1, 0, "", "", false },
    { pBypass, "bypass", "Bypass", Kind::Bool,     0,  1, 0, "", "", false },
};
// clang-format on
struct ParamValues
{
    double v[kNumParams];
    ParamValues()
    {
        for (const auto& p : kParams)
            v[p.index] = p.def;
    }
    double& operator[] (ParamId i) { return v[i]; }
    double operator[] (ParamId i) const { return v[i]; }
    bool on (ParamId i) const { return v[i] > 0.5; }
};
inline int findParam (const char* id)
{
    for (const auto& p : kParams)
        if (std::strcmp (p.id, id) == 0)
            return p.index;
    return -1;
}

} // namespace plug
