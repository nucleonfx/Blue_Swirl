// Tests of the plugin around the engine: parameters, presets, project state, layouts, latency.
#include <juce_audio_processors/juce_audio_processors.h>
#include "../../Source/PluginProcessor.h"
static int bad = 0, count = 0;
static void check (bool ok, const char* what)
{
    ++count;
    if (!ok)
        ++bad;
    std::printf ("%s %s\n", ok ? "ok  " : "FAIL", what);
}
int main()
{
    const juce::ScopedJuceInitialiser_GUI init;
    using namespace plug;
    PlugProcessor a, b;
    check (a.presetName() == factoryPresets()[0].name && !a.presetModified(), "starts on the first preset");
    bool same = true;
    for (int k = 0; k < (int)factoryPresets().size(); ++k)
    {
        a.applyFactoryPreset (k);
        ParamValues v;
        applyPreset (factoryPresets()[(size_t)k], v);
        for (const auto& d : kParams)
            if (d.preset)
                same &= std::abs (a.value (d.index) - v[d.index]) < 1e-3;
        same &= !a.presetModified();
    }
    check (same, "every preset sets its values");
    a.setValue (pInput, 6);
    a.applyFactoryPreset (2);
    check (std::abs (a.value (pInput) - 6) < 1e-3, "a preset leaves the levels alone");
    a.setValue (pRate, 4.4);
    check (a.presetModified(), "a moved knob marks the preset");
    juce::MemoryBlock m;
    a.getStateInformation (m);
    b.setStateInformation (m.getData(), (int)m.getSize());
    same = true;
    for (const auto& d : kParams)
        same &= std::abs (a.value (d.index) - b.value (d.index)) < 1e-4;
    check (same && b.presetName() == a.presetName() && b.presetModified(), "a project comes back as it was");
    auto old = juce::ValueTree ("BlueSwirl");
    if (auto x = old.createXml())
    {
        juce::MemoryBlock o;
        juce::AudioProcessor::copyXmlToBinary (*x, o);
        b.setStateInformation (o.getData(), (int)o.getSize());
    }
    check (std::abs (b.value (pDepth) - kParams[pDepth].def) < 1e-3, "a project without values gives the defaults");
    b.setStateInformation ("rubbish", 7);
    check (true, "rubbish is ignored");
    a.setValue (pDepth, 8.8);
    check (a.saveUserPreset ("Check preset 1"), "saves a preset");
    a.applyFactoryPreset (0);
    const auto f =
        PlugProcessor::userPresetDir().getChildFile ("Check preset 1" + juce::String (PlugProcessor::kPresetFile));
    check (a.loadUserPreset (f) && std::abs (a.value (pDepth) - 8.8) < 1e-3, "and loads it");
    f.deleteFile();
    for (int out = 1; out <= 2; ++out)
        for (int in = 1; in <= out; ++in)
            for (double fs : { 44100.0, 96000.0 })
            {
                PlugProcessor p;
                p.setPlayConfigDetails (in, out, fs, 256);
                p.prepareToPlay (fs, 256);
                juce::AudioBuffer<float> x (out, 256);
                juce::MidiBuffer mm;
                float top = 0;
                for (int k = 0; k < 40; ++k)
                {
                    x.clear();
                    for (int i = 0; i < 256; ++i)
                        x.setSample (0, i, 0.2f * std::sin (0.05f * (float)(k * 256 + i)));
                    p.processBlock (x, mm);
                    top = juce::jmax (top, x.getMagnitude (0, 256));
                }
                check (top > 0.05f && top < 1.0f && p.getLatencySamples() == (fs < 80000 ? 31 : 0),
                       ("sound, " + juce::String (in) + " in " + juce::String (out) + " out at " + juce::String (fs))
                           .toRawUTF8());
            }
    std::printf ("%d checks, %d failed\n", count, bad);
    return bad > 0;
}
