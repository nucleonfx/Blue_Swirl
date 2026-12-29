// Headless picture of the window: render_editor out.png scale [open=1] [info=1] [preset=Name] [param=value ...]
#include <juce_audio_processors/juce_audio_processors.h>
#include "../../Source/PluginEditor.h"

int main (int argc, char** argv)
{
    const juce::ScopedJuceInitialiser_GUI init;
    if (argc < 3)
    {
        std::puts ("usage: render_editor out.png scale [open=1] [info=1] [preset=Name] [param=value ...]");
        return 2;
    }
    PlugProcessor proc;
    bool open = false, info = false;
    for (int i = 3; i < argc; ++i)
    {
        const juce::String a (argv[i]), key = a.upToFirstOccurrenceOf ("=", false, false),
                                        v = a.fromFirstOccurrenceOf ("=", false, false);
        if (key == "open")
            open = v == "1";
        else if (key == "info")
            info = v == "1";
        else if (key == "preset")
        {
            for (int k = 0; k < (int)plug::factoryPresets().size(); ++k)
                if (v == plug::factoryPresets()[(size_t)k].name)
                    proc.applyFactoryPreset (k);
        }
        else if (const int id = plug::findParam (key.toRawUTF8()); id >= 0)
            proc.setValue (id, v.getDoubleValue());
        else
        {
            std::printf ("unknown: %s\n", key.toRawUTF8());
            return 2;
        }
    }
    std::unique_ptr<juce::AudioProcessorEditor> editor (proc.createEditor());
    auto& panel = dynamic_cast<PlugEditor*> (editor.get())->getPanel();
    panel.setOpen (open);
    if (info)
        panel.showInfo();
    const auto image =
        editor->createComponentSnapshot (editor->getLocalBounds(), true, juce::String (argv[2]).getFloatValue());
    const auto out = juce::File::getCurrentWorkingDirectory().getChildFile (juce::String (argv[1]));
    out.deleteFile();
    juce::FileOutputStream stream (out);
    juce::PNGImageFormat().writeImageToStream (image, stream);
    return 0;
}
