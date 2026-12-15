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
const juce::Colour accent{0xffe0452b};     // molten red
const juce::Colour accent2{0xffff9b3d};    // amber
const juce::Colour good{0xff4caf7a};
const juce::Colour gridBar{0xff4a4e5a};
const juce::Colour gridBeat{0xff2e313a};
const juce::Colour gridSub{0xff22252c};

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
