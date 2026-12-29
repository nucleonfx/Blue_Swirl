// Places on the pedal picture, in window pixels (the pictures are twice that). artwork/render.py prints them.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

// clang-format off
namespace layout
{
    constexpr int width = 408, bar = 44, strip = 74, pedalH = 512, knobCell = 92, knobFrames = 61, knobColumns = 21;
    // top left corner of each knob cell
    const juce::Point<int> knobAt[3] { { 42, 94 }, { 158, 94 }, { 272, 94 } };
    // pieces that change: the slide switch, the lamp, the button; and the part that switches when clicked
    const juce::Rectangle<int> slide { 67, 40, 102, 44 }, lamp { 248, 51, 26, 26 }, button { 90, 410, 228, 76 }, foot { 0, 405, 408, 107 };
}
namespace colours
{
    const juce::Colour ground { 0xff1b1c1e }, print { 0xfff1f3f4 }, blue { 0xff3f9fd6 }, knob { 0xff16181b }, pointer { 0xffff5a2c };
}
// clang-format on
