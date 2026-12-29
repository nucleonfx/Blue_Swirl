#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace plug;

juce::AudioProcessorValueTreeState::ParameterLayout PlugProcessor::makeLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (const auto& d : kParams)
    {
        const juce::ParameterID id{ d.id, d.since };
        if (d.kind == Kind::Bool)
            layout.add (std::make_unique<juce::AudioParameterBool> (id, d.name, d.def > 0.5));
        else if (d.kind == Kind::Choice)
            layout.add (std::make_unique<juce::AudioParameterChoice> (
                id, d.name, juce::StringArray::fromTokens (d.choices, "|", {}), (int)d.def));
        else
        {
            const int decimals = d.hi - d.lo > 100.0 ? 0 : 1;
            layout.add (std::make_unique<juce::AudioParameterFloat> (
                id, d.name, juce::NormalisableRange<float> ((float)d.lo, (float)d.hi), (float)d.def,
                juce::AudioParameterFloatAttributes().withLabel (d.unit).withStringFromValueFunction (
                    [decimals] (float v, int) { return juce::String (v, decimals); })));
        }
    }
    return layout;
}

PlugProcessor::PlugProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "BlueSwirl", makeLayout())
{
    for (const auto& d : kParams)
    {
        params[(size_t)d.index] = apvts.getParameter (d.id);
        raw[(size_t)d.index] = apvts.getRawParameterValue (d.id);
    }
    applyFactoryPreset (0);
}

static double limitTo (const ParamDef& d, double v)
{
    return juce::jlimit (d.lo, d.hi, v);
}

void PlugProcessor::setValue (int id, double realValue)
{
    auto* p = param (id);
    const float to = p->convertTo0to1 ((float)limitTo (kParams[id], realValue));
    if (juce::approximatelyEqual (p->getValue(), to))
        return;
    p->beginChangeGesture();
    p->setValueNotifyingHost (to);
    p->endChangeGesture();
}

ParamValues PlugProcessor::currentParams() const
{
    ParamValues v;
    for (int i = 0; i < kNumParams; ++i)
        v.v[i] = value (i);
    return v;
}

//============================================================================== presets
void PlugProcessor::applyFactoryPreset (int index)
{
    const auto& p = factoryPresets()[(size_t)juce::jlimit (0, (int)factoryPresets().size() - 1, index)];
    applyPreset (p, loaded);
    for (const auto& d : kParams)
        if (d.preset)
            setValue (d.index, loaded[d.index]);
    apvts.state.setProperty ("presetName", juce::String (p.name), nullptr);
}

bool PlugProcessor::presetModified() const
{
    for (const auto& d : kParams)
        if (d.preset && std::abs (value (d.index) - loaded[d.index]) > 0.0015 * (d.hi - d.lo))
            return true;
    return false;
}

juce::File PlugProcessor::userPresetDir()
{
    auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
#if JUCE_MAC
    base = base.getChildFile ("Application Support");
#endif
    return base.getChildFile (about::kMaker).getChildFile (about::kProduct).getChildFile ("Presets");
}

juce::Array<juce::File> PlugProcessor::userPresets()
{
    auto files = userPresetDir().findChildFiles (juce::File::findFiles, false, "*" + juce::String (kPresetFile));
    std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b)
               { return a.getFileName().compareNatural (b.getFileName()) < 0; });
    return files;
}

bool PlugProcessor::saveUserPreset (const juce::String& rawName)
{
    auto name = rawName.trim();
    for (const auto& p : factoryPresets())
        if (name.equalsIgnoreCase (p.name))
            name << " (user)";
    const auto fileName = juce::File::createLegalFileName (name);
    const auto dir = userPresetDir();
    if (fileName.isEmpty() || !dir.createDirectory())
        return false;

    juce::XmlElement root ("BlueSwirlPreset");
    root.setAttribute ("name", name);
    root.setAttribute ("version", 1);
    for (const auto& d : kParams)
        if (d.preset)
        {
            auto* e = root.createNewChildElement ("P");
            e->setAttribute ("id", d.id);
            e->setAttribute ("value", value (d.index));
        }
    if (!root.writeTo (dir.getChildFile (fileName + kPresetFile)))
        return false;
    loaded = currentParams();
    apvts.state.setProperty ("presetName", name, nullptr);
    return true;
}

bool PlugProcessor::loadUserPreset (const juce::File& file)
{
    const auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr || !xml->hasTagName ("BlueSwirlPreset"))
        return false;
    for (const auto& d : kParams)
        if (d.preset)
            loaded[d.index] = d.def; // missing in an older file: the default
    for (auto* e : xml->getChildWithTagNameIterator ("P"))
        if (const int i = findParam (e->getStringAttribute ("id").toRawUTF8()); i >= 0 && kParams[i].preset)
            if (const double v = e->getDoubleAttribute ("value", kParams[i].def); std::isfinite (v))
                loaded.v[i] = limitTo (kParams[i], v);
    for (const auto& d : kParams)
        if (d.preset)
            setValue (d.index, loaded[d.index]);
    apvts.state.setProperty ("presetName", xml->getStringAttribute ("name", file.getFileNameWithoutExtension()),
                             nullptr);
    return true;
}

//============================================================================== audio
bool PlugProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto mono = juce::AudioChannelSet::mono(), stereo = juce::AudioChannelSet::stereo();
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    return (in == mono && (out == mono || out == stereo)) || (in == stereo && out == stereo);
}

void PlugProcessor::prepareToPlay (double sampleRate, int)
{
    engine.setParams (currentParams());
    engine.prepare (sampleRate);
    setLatencySamples (engine.latencySamples());
}

void PlugProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    const juce::ScopedNoDenormals noDenormals;
    const int channels = juce::jmin (buffer.getNumChannels(), juce::jmax (1, getTotalNumOutputChannels())),
              length = buffer.getNumSamples();
    if (channels < 1 || length < 1)
        return;
    if (getTotalNumInputChannels() < 1)
        buffer.clear();
    else if (channels > 1 && getTotalNumInputChannels() == 1)
        buffer.copyFrom (1, 0, buffer, 0, 0, length);
    engine.setParams (currentParams());
    engine.process (buffer.getArrayOfWritePointers(), channels, length);
}

//============================================================================== project state
void PlugProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("stateVersion", 1, nullptr);
    juce::StringArray values; // what the preset was, so that its * survives a reload
    for (const auto& d : kParams)
        if (d.preset)
            values.add (juce::String (d.id) + "=" + juce::String (loaded[d.index], 5));
    state.setProperty ("presetValues", values.joinIntoString (";"), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void PlugProcessor::setStateInformation (const void* data, int size)
{
    const auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || !xml->hasTagName (apvts.state.getType()))
        return;
    apvts.replaceState (juce::ValueTree::fromXml (*xml)); // parameters that are not in it go to their defaults
    for (const auto& d : kParams)
        loaded[d.index] = d.def;
    for (const auto& item :
         juce::StringArray::fromTokens (apvts.state.getProperty ("presetValues").toString(), ";", {}))
        if (const int i = findParam (item.upToFirstOccurrenceOf ("=", false, false).toRawUTF8()); i >= 0)
            loaded.v[i] = limitTo (kParams[i], item.fromFirstOccurrenceOf ("=", false, false).getDoubleValue());
}

juce::AudioProcessorEditor* PlugProcessor::createEditor()
{
    return new PlugEditor (*this);
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PlugProcessor();
}
