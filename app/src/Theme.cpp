#include "Theme.h"

namespace theme {

juce::Colour forGroup(mdm::TrackGroup g) {
    switch (g) {
        case mdm::TrackGroup::Kick: return juce::Colour(0xffe0452b);
        case mdm::TrackGroup::Snare: return juce::Colour(0xffffb23d);
        case mdm::TrackGroup::HiHat: return juce::Colour(0xff4fc3d9);
        case mdm::TrackGroup::Cymbals: return juce::Colour(0xff8fa8ff);
        case mdm::TrackGroup::Toms: return juce::Colour(0xff6fd08c);
        case mdm::TrackGroup::Count: break;
    }
    return text;
}

juce::Colour forSection(int t) {
    static const juce::uint32 c[] = {0xff5b6b8c, 0xff8c4a3c, 0xff8c7a3c, 0xffb0402c, 0xff5b8c6b,
                                     0xff7a2c8c, 0xff2c7a8c, 0xff4a5b7a, 0xff6b5b8c, 0xff3c3c46};
    return juce::Colour(c[static_cast<size_t>(t) % 10]);
}

LookAndFeel::LookAndFeel() {
    setColourScheme({bg, panel, panelLight, outline, text, accent, juce::Colours::white, accent2, text});
    setColour(juce::ResizableWindow::backgroundColourId, bg);
    setColour(juce::TextButton::buttonColourId, panelLight);
    setColour(juce::TextButton::buttonOnColourId, accent);
    setColour(juce::TextButton::textColourOffId, text);
    setColour(juce::ComboBox::backgroundColourId, panelLight);
    setColour(juce::ComboBox::outlineColourId, outline);
    setColour(juce::PopupMenu::backgroundColourId, panel);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, accent.withAlpha(0.6f));
    setColour(juce::Slider::trackColourId, accent);
    setColour(juce::Slider::backgroundColourId, panelLight);
    setColour(juce::Slider::thumbColourId, text);
    setColour(juce::Slider::textBoxBackgroundColourId, panelLight);
    setColour(juce::Slider::textBoxOutlineColourId, outline);
    setColour(juce::Label::textColourId, text);
    setColour(juce::ToggleButton::tickColourId, accent);
    setColour(juce::ToggleButton::textColourId, text);
    setColour(juce::TextEditor::backgroundColourId, panelLight);
    setColour(juce::TextEditor::outlineColourId, outline);
    setColour(juce::ListBox::backgroundColourId, panel);
    setColour(juce::ScrollBar::thumbColourId, outline.brighter(0.3f));
    setColour(juce::TableHeaderComponent::backgroundColourId, panelLight);
    setColour(juce::TableHeaderComponent::textColourId, text);
    setColour(juce::TooltipWindow::backgroundColourId, panelLight);
    setColour(juce::GroupComponent::outlineColourId, outline);
    setColour(juce::GroupComponent::textColourId, textDim);
}

void LookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour& base, bool over, bool down) {
    auto r = b.getLocalBounds().toFloat().reduced(0.5f);
    auto c = b.getToggleState() ? accent : base;
    if (down) c = c.brighter(0.15f);
    else if (over) c = c.brighter(0.07f);
    g.setColour(c);
    g.fillRoundedRectangle(r, 4.0f);
    g.setColour(outline.brighter(0.1f));
    g.drawRoundedRectangle(r, 4.0f, 1.0f);
}

void LookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) {
    auto r = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y), static_cast<float>(w), static_cast<float>(h)).reduced(3);
    const float radius = juce::jmin(r.getWidth(), r.getHeight()) / 2;
    const auto c = r.getCentre();
    juce::Path bgArc, valArc;
    bgArc.addCentredArc(c.x, c.y, radius, radius, 0, start, end, true);
    valArc.addCentredArc(c.x, c.y, radius, radius, 0, start, start + pos * (end - start), true);
    g.setColour(panelLight);
    g.strokePath(bgArc, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour(accent);
    g.strokePath(valArc, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void LookAndFeel::drawLinearSlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                   juce::Slider::SliderStyle style, juce::Slider& s) {
    if (style != juce::Slider::LinearHorizontal) {
        LookAndFeel_V4::drawLinearSlider(g, x, y, w, h, pos, 0, 0, style, s);
        return;
    }
    const float cy = static_cast<float>(y) + static_cast<float>(h) * 0.5f;
    g.setColour(panelLight);
    g.fillRoundedRectangle(static_cast<float>(x), cy - 2.5f, static_cast<float>(w), 5.0f, 2.5f);
    g.setColour(s.isEnabled() ? accent : textDim);
    g.fillRoundedRectangle(static_cast<float>(x), cy - 2.5f, pos - static_cast<float>(x), 5.0f, 2.5f);
    g.setColour(text);
    g.fillEllipse(pos - 6.0f, cy - 6.0f, 12.0f, 12.0f);
}

juce::Font LookAndFeel::getComboBoxFont(juce::ComboBox&) { return juce::Font(juce::FontOptions(13.0f)); }
juce::Font LookAndFeel::getTextButtonFont(juce::TextButton&, int h) { return juce::Font(juce::FontOptions(juce::jmin(13.0f, static_cast<float>(h) * 0.55f))); }

}  // namespace theme
