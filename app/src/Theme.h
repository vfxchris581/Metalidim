#pragma once
#include <juce_gui_extra/juce_gui_extra.h>

#include "metalidim/Types.h"

namespace theme {
const juce::Colour bg{0xff121316};
const juce::Colour panel{0xff1b1d22};
const juce::Colour panelLight{0xff252830};
const juce::Colour outline{0xff33363f};
const juce::Colour text{0xffe4e6eb};
const juce::Colour textDim{0xff8b909c};
// Palette: red, white, grey and black, with purple for the "evil" touches.
const juce::Colour accent{0xffd61f2c};     // blood red
const juce::Colour accentDark{0xff7a0f18};
const juce::Colour accent2{0xffe8e8ec};    // bone white (playhead, highlights)
const juce::Colour evil{0xff8a3ffc};       // purple
const juce::Colour good{0xffd9d9de};       // "verified" marks
const juce::Colour gridBar{0xff4a4e5a};
const juce::Colour gridBeat{0xff2e313a};
const juce::Colour gridSub{0xff22252c};
// Translucent fills used over the background art in the main window.
const juce::Colour glassPanel = panel.withAlpha(0.80f);
const juce::Colour glassRow = panel.withAlpha(0.42f);

juce::Colour forGroup(mdm::TrackGroup g);
juce::Colour forSection(int sectionType);

class LookAndFeel : public juce::LookAndFeel_V4 {
public:
    LookAndFeel();
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawRotarySlider(juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawLinearSlider(juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                          juce::Slider::SliderStyle, juce::Slider&) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override;
    juce::Font getTextButtonFont(juce::TextButton&, int buttonHeight) override;
};
}  // namespace theme
