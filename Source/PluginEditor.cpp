#include "PluginEditor.h"
#include "Layout.h"
#include <BinaryData.h>

using namespace plug;
enum
{
    kUser = 1001
};

static void put (juce::Graphics& g, const PedalLook& look, const juce::String& s, float size, juce::Rectangle<float> r,
                 juce::Justification j, juce::Colour c = colours::print)
{
    g.setColour (c);
    g.setFont (look.font (size));
    g.drawText (s, r, j, false);
}

PedalLook::PedalLook()
{
    face = juce::Typeface::createSystemTypefaceFor (BinaryData::PanelSansBold_ttf,
                                                    (size_t)BinaryData::PanelSansBold_ttfSize);
    const juce::Colour bar{ 0xff232529 }, light{ 0xffe6e6e2 };
    setColour (juce::PopupMenu::backgroundColourId, bar);
    setColour (juce::PopupMenu::textColourId, light);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, colours::blue.darker (0.4f));
    setColour (juce::AlertWindow::backgroundColourId, bar);
    setColour (juce::AlertWindow::textColourId, light);
    setColour (juce::TextButton::textColourOffId, light);
    setColour (juce::TextButton::textColourOnId, light);
}
void PedalLook::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (juce::Colour (b.getToggleState() ? 0xff2d5f7c : 0xff2b2d31)
                     .brighter (down   ? 0.25f
                                : over ? 0.12f
                                       : 0.0f));
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (juce::Colour (0xff45484d));
    g.drawRoundedRectangle (r, 3.0f, 1.0f);
}

//============================================================================== pictures
Pictures::Pictures()
{
    auto load = [] (const char* d, int n)
    {
        return juce::SoftwareImageType().convert (
            juce::ImageFileFormat::loadFrom (d, (size_t)n).convertedToFormat (juce::Image::RGB));
    };
    panel = load (BinaryData::panel_jpg, BinaryData::panel_jpgSize);
    other = load (BinaryData::other_jpg, BinaryData::other_jpgSize);
    knobs = load (BinaryData::knobs_jpg, BinaryData::knobs_jpgSize);
}

static juce::Image resized (const juce::Image& in, juce::Rectangle<int> source, int w, int h)
{
    juce::Image result (juce::Image::RGB, w, h, false, juce::SoftwareImageType());
    const juce::Image::BitmapData src (in, juce::Image::BitmapData::readOnly);
    juce::Image::BitmapData dst (result, juce::Image::BitmapData::writeOnly);
    using Span = std::vector<std::pair<int, float>>;
    auto spans = [] (int from, int length, int count)
    {
        std::vector<Span> all ((size_t)count);
        const double step = (double)length / count;
        for (int i = 0; i < count; ++i)
        {
            const double a = i * step, b = a + step;
            for (int k = (int)a; k < juce::jmin (length, (int)std::ceil (b)); ++k)
                if (const double part = (juce::jmin (b, k + 1.0) - juce::jmax (a, (double)k)) / step; part > 1e-6)
                    all[(size_t)i].push_back ({ from + k, (float)part });
        }
        return all;
    };
    const auto cols = spans (source.getX(), source.getWidth(), w), rows = spans (source.getY(), source.getHeight(), h);
    std::vector<float> sum ((size_t)w * 3);
    for (int y = 0; y < h; ++y)
    {
        std::fill (sum.begin(), sum.end(), 0.0f);
        for (const auto& row : rows[(size_t)y])
        {
            const auto* line = src.getLinePointer (row.first);
            for (int x = 0; x < w; ++x)
                for (const auto& col : cols[(size_t)x])
                {
                    const auto* q = line + col.first * src.pixelStride;
                    const float m = row.second * col.second;
                    for (int c = 0; c < 3; ++c)
                        sum[(size_t)(x * 3 + c)] += m * q[c];
                }
        }
        for (int x = 0; x < w; ++x)
        {
            auto* q = dst.getPixelPointer (x, y);
            for (int c = 0; c < 3; ++c)
                q[c] = (juce::uint8)juce::jlimit (0, 255, juce::roundToInt (sum[(size_t)(x * 3 + c)]));
        }
    }
    return result;
}

void Pictures::draw (juce::Graphics& g, const juce::Image& from, juce::Rectangle<int> source, juce::Point<int> at,
                     bool keep)
{
    const float s = juce::jlimit (0.2f, 6.0f, (float)g.getInternalContext().getPhysicalPixelScaleFactor());
    if (std::abs (s - scale) > 1.0e-5f)
    {
        scale = s;
        ready.clear();
    }
    const auto key = juce::String (&from == &panel ? "p" : "o") + source.toString();
    auto image = keep && ready.count (key) > 0
                     ? ready[key]
                     : resized (from, source * 2, juce::jmax (1, juce::roundToInt (s * (float)source.getWidth())),
                                juce::jmax (1, juce::roundToInt (s * (float)source.getHeight())));
    if (keep)
        ready[key] = image;
    g.setOpacity (1.0f);
    g.drawImage (
        image, juce::Rectangle<float> ((float)at.x, (float)at.y, (float)source.getWidth(), (float)source.getHeight()));
}

//============================================================================== knob
Knob::Knob (PlugProcessor& p, int param, PedalLook& l, Pictures& pi, int w)
    : id (param),
      which (w),
      look (l),
      pics (pi),
      link (*p.param (param), *this)
{
    setSliderStyle (RotaryVerticalDrag);
    setTextBoxStyle (NoTextBox, true, 0, 0);
    setTitle (kParams[id].name);
    onValueChange = [this] { repaint(); };
}
void Knob::mouseDown (const juce::MouseEvent& e)
{
    if (!e.mods.isLeftButtonDown())
        return;
    drag = std::make_unique<ScopedDragNotification> (*this);
    lastY = e.position.y;
    position = valueToProportionOfLength (getValue());
    repaint();
}
void Knob::mouseDrag (const juce::MouseEvent& e)
{
    if (drag == nullptr)
        return;
    position = juce::jlimit (0.0, 1.0, position + (lastY - e.position.y) / (e.mods.isShiftDown() ? 2000.0 : 220.0));
    lastY = e.position.y;
    setValue (proportionOfLengthToValue (position), juce::sendNotificationSync);
}
void Knob::mouseUp (const juce::MouseEvent&)
{
    drag = nullptr;
    repaint();
}
void Knob::mouseDoubleClick (const juce::MouseEvent&)
{
    const ScopedDragNotification once (*this);
    setValue (kParams[id].def, juce::sendNotificationSync);
}
void Knob::paint (juce::Graphics& g)
{
    const auto c = getLocalBounds().toFloat().getCentre();
    const auto part = (float)valueToProportionOfLength (getValue());
    if (which >= 0)
    {
        const int q = juce::roundToInt (part * (float)(layout::knobFrames - 1)) + which * layout::knobFrames,
                  n = layout::knobCell;
        pics.draw (g, pics.knobs, { q % layout::knobColumns * n, q / layout::knobColumns * n, n, n }, {}, false);
    }
    else
    {
        const float r = 15.0f, a = juce::degreesToRadians (-150.0f + 300.0f * part);
        const auto disc = juce::Rectangle<float> (2 * r, 2 * r).withCentre (c);
        g.setColour (colours::knob);
        g.fillEllipse (disc);
        g.setColour (juce::Colour (0xff50555c));
        g.drawEllipse (disc, 1.5f);
        juce::Path tip;
        tip.addRectangle (-1.3f, -r + 1.0f, 2.6f, 9.0f);
        g.setColour (colours::pointer);
        g.fillPath (tip, juce::AffineTransform::rotation (a).translated (c));
    }
    if (drag != nullptr)
    {
        const auto& d = kParams[id];
        const auto text = id == pRate ? juce::String (circuit::Modulator::hertz (getValue() / 10.0), 2) + " Hz"
                                      : (d.lo < 0 && getValue() > 0.049 ? "+" : "") + juce::String (getValue(), 1) +
                                            (juce::String (d.unit).isEmpty() ? "" : " " + juce::String (d.unit));
        const auto box = juce::Rectangle<float> (60, 20).withCentre (c);
        g.setColour (juce::Colour (0xe0101113));
        g.fillRoundedRectangle (box, 3.0f);
        put (g, look, text, 13.0f, box, juce::Justification::centred);
    }
}

Switch::Switch (PlugProcessor& p, int param, std::function<void (juce::Graphics&, Switch&, bool)> f)
    : juce::Button (kParams[param].name),
      draw (std::move (f)),
      link (*p.param (param), *this)
{
    setClickingTogglesState (true);
}

//============================================================================== panel
PedalPanel::PedalPanel (PlugProcessor& p)
    : proc (p),
      rate (p, pRate, look, pics, 0),
      depth (p, pDepth, look, pics, 1),
      tone (p, pTone, look, pics, 2),
      input (p, pInput, look, pics, -1),
      output (p, pOutput, look, pics, -1),
      slide (p, pOut2,
             [this] (juce::Graphics& g, Switch& s, bool)
             {
                 if (!s.getToggleState())
                     pics.draw (g, pics.other, layout::slide, {});
             }),
      foot (p, pBypass,
            [this] (juce::Graphics& g, Switch& s, bool)
            {
                if (s.getToggleState())
                    pics.draw (g, pics.other, layout::button,
                               layout::button.getPosition() - layout::foot.getPosition());
            }),
      mono (p, pMono,
            [this] (juce::Graphics& g, Switch& s, bool over)
            {
                look.drawButtonBackground (g, s, {}, over, false);
                put (g, look, "Mono", 13.0f, s.getLocalBounds().toFloat(), juce::Justification::centred);
            })
{
    setLookAndFeel (&look);
    setOpaque (true);
    for (auto* b : { &prev, &name, &next, &loadB, &saveB, &io, &about })
        addAndMakeVisible (b);
    for (juce::Component* c : { (juce::Component*)&rate, (juce::Component*)&depth, (juce::Component*)&tone,
                                (juce::Component*)&slide, (juce::Component*)&foot })
        addAndMakeVisible (c);
    addChildComponent (input);
    addChildComponent (output);
    addChildComponent (mono);
    addChildComponent (info);
    prev.onClick = [this] { step (-1); };
    next.onClick = [this] { step (1); };
    name.onClick = [this] { presetMenu(); };
    loadB.onClick = [this] { load(); };
    saveB.onClick = [this] { save(); };
    io.onClick = [this] { setOpen (!open); };
    about.onClick = [this] { showInfo(); };
    open = (bool)proc.apvts.state.getProperty ("ioOpen", false);
    setSize (layout::width, fullHeight());
    timerCallback();
    startTimerHz (30);
}
PedalPanel::~PedalPanel()
{
    stopTimer();
    setLookAndFeel (nullptr);
}
int PedalPanel::pedalTop() const
{
    return layout::bar + (open ? layout::strip : 0);
}
int PedalPanel::fullHeight() const
{
    return pedalTop() + layout::pedalH;
}

void PedalPanel::setOpen (bool o)
{
    if (o == open)
        return;
    open = o;
    proc.apvts.state.setProperty ("ioOpen", open, nullptr);
    setSize (layout::width, fullHeight());
    resized();
    repaint();
    if (onHeightChange)
        onHeightChange();
}

void PedalPanel::resized()
{
    int x = 8;
    auto next1 = [&] (juce::Component& c, int w)
    {
        c.setBounds (x, 9, w, 26);
        x += w + 5;
    };
    next1 (prev, 24);
    next1 (name, 156);
    next1 (next, 24);
    next1 (loadB, 46);
    next1 (saveB, 46);
    next1 (io, 40);
    next1 (about, 26);
    // the level controls stand above the three knobs of the pedal
    auto above = [] (int i, int w, int h)
    {
        return juce::Rectangle<int> (w, h).withCentre (
            { layout::knobAt[i].x + layout::knobCell / 2, layout::bar + 26 });
    };
    input.setBounds (above (0, 60, 44));
    output.setBounds (above (1, 60, 44));
    mono.setBounds (above (2, 70, 26));
    for (juce::Component* c : { (juce::Component*)&input, (juce::Component*)&output, (juce::Component*)&mono })
        c->setVisible (open);
    const juce::Point<int> o{ 0, pedalTop() };
    Knob* k[3]{ &rate, &depth, &tone };
    for (int i = 0; i < 3; ++i)
        k[i]->setBounds (juce::Rectangle<int> (layout::knobCell, layout::knobCell) + o + layout::knobAt[i]);
    slide.setBounds (layout::slide + o);
    foot.setBounds (layout::foot + o);
    info.setBounds (getLocalBounds());
}

void PedalPanel::paint (juce::Graphics& g)
{
    g.fillAll (colours::ground);
    if (open)
        for (int i = 0; i < 2; ++i)
            put (g, look, i == 0 ? "Input" : "Output", 13,
                 juce::Rectangle<float> (80, 18).withCentre (
                     { (float)(layout::knobAt[i].x + layout::knobCell / 2), (float)layout::bar + 56 }),
                 juce::Justification::centred);
    pics.draw (g, pics.panel, { layout::width, layout::pedalH }, { 0, pedalTop() });
    if (!power)
        pics.draw (g, pics.other, layout::lamp, layout::lamp.getPosition() + juce::Point<int> (0, pedalTop()));
}

void PedalPanel::timerCallback()
{
    if (const bool stored = (bool)proc.apvts.state.getProperty ("ioOpen", false); stored != open)
        setOpen (stored); // a project was loaded
    if (const bool on = !proc.isOn (pBypass); on != power)
    {
        power = on;
        repaint (layout::lamp + juce::Point<int> (0, pedalTop()));
    }
    name.setButtonText (proc.presetName() + (proc.presetModified() ? " *" : ""));
    io.setToggleState (open, juce::dontSendNotification);
}

//---------------------------------------------------- presets
void PedalPanel::presetMenu()
{
    files = PlugProcessor::userPresets();
    juce::PopupMenu m;
    m.setLookAndFeel (&look);
    const auto now = proc.presetName();
    const auto& all = factoryPresets();
    for (int i = 0; i < (int)all.size(); ++i)
        m.addItem (i + 1, all[(size_t)i].name, true, now == all[(size_t)i].name);
    if (!files.isEmpty())
        m.addSeparator();
    for (int i = 0; i < files.size(); ++i)
    {
        const auto n = files[i].getFileNameWithoutExtension();
        m.addItem (kUser + i, n, true, now == n);
    }
    juce::Component::SafePointer<PedalPanel> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (name),
                     [safe] (int r)
                     {
                         if (safe != nullptr && r > 0)
                             safe->choose (r);
                     });
}
void PedalPanel::choose (int id)
{
    if (id >= kUser)
    {
        if (id - kUser < files.size())
            proc.loadUserPreset (files[id - kUser]);
    }
    else
        proc.applyFactoryPreset (id - 1);
    timerCallback();
}
void PedalPanel::step (int delta)
{
    files = PlugProcessor::userPresets();
    const auto now = proc.presetName();
    const int factory = (int)factoryPresets().size(), n = factory + files.size();
    int at = -1;
    for (int i = 0; i < n; ++i)
        if (now == (i < factory ? juce::String (factoryPresets()[(size_t)i].name)
                                : files[i - factory].getFileNameWithoutExtension()))
            at = i;
    at = at < 0 ? 0 : (at + delta + n) % n;
    choose (at < factory ? at + 1 : kUser + at - factory);
}
void PedalPanel::save()
{
    auto* w = new juce::AlertWindow (
        "Save preset", "Name (a user preset with this name is replaced):", juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", proc.presetName());
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<PedalPanel> safe (this);
    w->enterModalState (
        true,
        juce::ModalCallbackFunction::create (
            [safe, w] (int r)
            {
                if (r == 1 && safe != nullptr && !safe->proc.saveUserPreset (w->getTextEditorContents ("name")))
                    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Save preset",
                                                            "The preset could not be saved. Try another name.");
            }),
        true);
}
void PedalPanel::load()
{
    const auto dir = PlugProcessor::userPresetDir();
    dir.createDirectory();
    chooser =
        std::make_unique<juce::FileChooser> ("Load a preset", dir, "*" + juce::String (PlugProcessor::kPresetFile));
    juce::Component::SafePointer<PedalPanel> safe (this);
    chooser->launchAsync (
        juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safe] (const juce::FileChooser& c)
        {
            if (safe != nullptr && c.getResult() != juce::File() && !safe->proc.loadUserPreset (c.getResult()))
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Load a preset",
                                                        c.getResult().getFileName() + " could not be read.");
        });
}

static juce::Rectangle<float> infoCard (juce::Rectangle<int> window)
{
    return window.toFloat().withSizeKeepingCentre (330, 246);
}
static juce::Rectangle<float> infoLink (juce::Rectangle<int> window)
{
    return infoCard (window).withTrimmedBottom (12).removeFromBottom (24);
}

void PedalPanel::Info::paint (juce::Graphics& g)
{
    using namespace plug::about;
    const auto c = juce::Justification::centred;
    const juce::Colour soft{ 0xffb9bdc2 };
    g.fillAll (juce::Colours::black.withAlpha (0.6f));
    auto r = infoCard (getLocalBounds());
    g.setColour (juce::Colour (0xff232529));
    g.fillRoundedRectangle (r, 6);
    r.removeFromTop (14);
    put (g, look, kProduct, 24, r.removeFromTop (32), c);
    put (g, look, kTagline, 15, r.removeFromTop (24), c);
    g.setColour (juce::Colour (0xff50545a));
    g.fillRect (r.removeFromTop (17).withSizeKeepingCentre (70, 1));
    put (g, look, kCredit, 15, r.removeFromTop (24), c);
    put (g, look, kTool, 15, r.removeFromTop (22), c);
    put (g, look,
         juce::String ("Version ") + juce::String (JucePlugin_VersionString).upToLastOccurrenceOf (".0", false, false) +
             juce::String::fromUTF8 (" \xc2\xb7 \xc2\xa9 ") + kCopyright,
         13, r.removeFromTop (24), c, soft);
    put (g, look, kLicence, 13, r.removeFromTop (20), c, soft);
    put (g, look, kNotice, 13, r.removeFromTop (20), c, soft);
    const auto link = infoLink (getLocalBounds());
    const juce::String text ("Source code and licence");
    put (g, look, text, 13, link, c, soft);
    const float w = juce::GlyphArrangement::getStringWidth (look.font (13), text);
    g.fillRect (link.withSizeKeepingCentre (w, 1).translated (0, 7));
}
void PedalPanel::Info::mouseUp (const juce::MouseEvent& e)
{
    if (infoLink (getLocalBounds()).contains (e.position))
        juce::URL (about::kSourceUrl).launchInDefaultBrowser();
    else
        setVisible (false);
}

//============================================================================== window
PlugEditor::PlugEditor (PlugProcessor& p)
    : AudioProcessorEditor (p),
      proc (p),
      panel (p)
{
    addAndMakeVisible (panel);
    const float scale = juce::jlimit (
        0.6f, 2.0f,
        (float)proc.apvts.state.getProperty ("scale", 1.0f)); // read before the limits: setting those resizes
    panel.onHeightChange = [this]
    {
        const float s = (float)getWidth() / layout::width;
        applyLimits();
        setSize (getWidth(), juce::roundToInt (s * (float)panel.fullHeight()));
    };
    setResizable (true, true);
    applyLimits();
    setSize (juce::roundToInt (scale * layout::width), juce::roundToInt (scale * (float)panel.fullHeight()));
}
void PlugEditor::applyLimits()
{
    const auto h = (double)panel.fullHeight();
    getConstrainer()->setFixedAspectRatio (layout::width / h);
    getConstrainer()->setSizeLimits (juce::roundToInt (0.6 * layout::width), juce::roundToInt (0.6 * h),
                                     2 * layout::width, juce::roundToInt (2 * h));
}
void PlugEditor::resized()
{
    const float s = (float)getWidth() / layout::width;
    panel.setTransform (juce::AffineTransform::scale (s));
    panel.setTopLeftPosition (0, 0);
    proc.apvts.state.setProperty ("scale", s, nullptr);
}
