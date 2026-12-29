// Blue Swirl: the plugin around the engine. Host parameters, presets, project state.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include "About.h"
#include "dsp/Engine.h"
#include "dsp/Presets.h"

class PlugProcessor : public juce::AudioProcessor
{
public:
    PlugProcessor();

    void prepareToPlay (double sampleRate, int maxBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;
    juce::AudioProcessorParameter* getBypassParameter() const override
    {
        return param (plug::pBypass);
    } // the footswitch

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return plug::about::kProduct; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.1; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    //---- for the editor, on the message thread
    juce::RangedAudioParameter* param (int id) const { return params[(size_t)id]; }
    double value (int id) const { return (double)raw[(size_t)id]->load(); }
    bool isOn (int id) const { return value (id) > 0.5; }
    void setValue (int id, double realValue); // as one gesture, tells the host

    void applyFactoryPreset (int index);
    juce::String presetName() const { return apvts.state.getProperty ("presetName").toString(); }
    bool presetModified() const; // a control moved since the preset was loaded
    static juce::File userPresetDir();
    static juce::Array<juce::File> userPresets();
    bool saveUserPreset (const juce::String& name);
    bool loadUserPreset (const juce::File&);
    static constexpr const char* kPresetFile = ".blueswirl";

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout makeLayout();
    plug::ParamValues currentParams() const;

    std::array<juce::RangedAudioParameter*, (size_t)plug::kNumParams> params{};
    std::array<std::atomic<float>*, (size_t)plug::kNumParams> raw{};
    plug::Engine engine;
    plug::ParamValues loaded; // what the current preset set, for presetModified()

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PlugProcessor)
};
