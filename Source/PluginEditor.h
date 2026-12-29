// Blue Swirl: the window. A top bar, a fold-out strip for the levels, and the pedal. All places are in Layout.h.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <map>
#include "PluginProcessor.h"

struct PedalLook : juce::LookAndFeel_V4
{
    PedalLook();
    juce::Font font (float size) const { return juce::Font (juce::FontOptions (face).withHeight (size)); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return font (13.0f); }
    juce::Font getPopupMenuFont() override { return font (14.0f); }
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    juce::Typeface::Ptr face;
};

// The rendered pictures, brought to the size of the window once per scale (area average, so thin lines stay even)
class Pictures
{
public:
    Pictures();
    void draw (juce::Graphics&, const juce::Image& from, juce::Rectangle<int> source, juce::Point<int> at,
               bool keep = true);
    juce::Image panel, other, knobs; // other: Direct, lamp off, button pressed
private:
    std::map<juce::String, juce::Image> ready;
    float scale = 0.0f;
};

// A knob of the pedal (which = 0, 1, 2), or a small level control in the strip (which = -1)
class Knob : public juce::Slider
{
public:
    Knob (PlugProcessor&, int param, PedalLook&, Pictures&, int which);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    const int id, which;
    PedalLook& look;
    Pictures& pics;
    juce::SliderParameterAttachment link;
    std::unique_ptr<ScopedDragNotification> drag;
    float lastY = 0.0f;
    double position = 0.0;
};

// Slide switch, bypass and the Mono button: click to change over
class Switch : public juce::Button
{
public:
    Switch (PlugProcessor&, int param, std::function<void (juce::Graphics&, Switch&, bool over)>);
    void paintButton (juce::Graphics& g, bool over, bool) override { draw (g, *this, over); }

private:
    std::function<void (juce::Graphics&, Switch&, bool)> draw;
    juce::ButtonParameterAttachment link;
};

class PedalPanel : public juce::Component, private juce::Timer
{
public:
    explicit PedalPanel (PlugProcessor&);
    ~PedalPanel() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void setOpen (bool);
    bool isOpen() const { return open; }
    int fullHeight() const;
    std::function<void()> onHeightChange;
    void showInfo()
    {
        info.setVisible (true);
        info.toFront (false);
    }

private:
    void timerCallback() override;
    void presetMenu();
    void choose (int id);
    void step (int delta);
    void save();
    void load();
    int pedalTop() const;
    PlugProcessor& proc;
    PedalLook look;
    Pictures pics;
    juce::TextButton prev{ "<" }, name, next{ ">" }, loadB{ "Load" }, saveB{ "Save" }, io{ "I/O" }, about{ "i" };
    Knob rate, depth, tone, input, output;
    Switch slide, foot, mono;
    bool open = false, power = true;
    juce::Array<juce::File> files;
    std::unique_ptr<juce::FileChooser> chooser;
    struct Info : juce::Component
    {
        explicit Info (PedalLook& l)
            : look (l)
        {
        }
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;
        PedalLook& look;
    } info{ look };
};

class PlugEditor : public juce::AudioProcessorEditor
{
public:
    explicit PlugEditor (PlugProcessor&);
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff1b1c1e)); }
    PedalPanel& getPanel() { return panel; }

private:
    void applyLimits();
    PlugProcessor& proc;
    PedalPanel panel;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PlugEditor)
};
