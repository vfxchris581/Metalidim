#include "Theme.h"

namespace theme {

juce::Colour forGroup(mdm::TrackGroup g) {
    switch (g) {
        case mdm::TrackGroup::Kick: return juce::Colour(0xffe01e2e);     // red
        case mdm::TrackGroup::Snare: return juce::Colour(0xfff2f2f4);    // white
        case mdm::TrackGroup::HiHat: return juce::Colour(0xff9ea3ad);    // grey
        case mdm::TrackGroup::Cymbals: return juce::Colour(0xff9b55ff);  // purple
        case mdm::TrackGroup::Toms: return juce::Colour(0xffa8182a);     // dark blood red
        case mdm::TrackGroup::Count: break;
    }
    return text;
}

juce::Colour forSection(int t) {
    // Intro, Verse, Pre-Chorus, Chorus, Bridge, Breakdown, Solo, Interlude, Outro, Ending
    static const juce::uint32 c[] = {0xff45484f, 0xff6e1019, 0xff5a5d66, 0xffb3172a, 0xff3a3d44,
                                     0xff4b1a78, 0xff8c1424, 0xff2e3036, 0xff45484f, 0xff1c1c20};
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

void LookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& s) {
    auto r = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y), static_cast<float>(w), static_cast<float>(h)).reduced(3);
    const float radius = juce::jmin(r.getWidth(), r.getHeight()) / 2;
    const auto c = r.getCentre();
    const float angle = start + pos * (end - start);
    // Bipolar controls (EQ gain, pan) light up from the centre.
    const bool bipolar = s.getMinimum() < 0 && s.getMaximum() > 0;
    const float from = bipolar ? start + static_cast<float>(s.valueToProportionOfLength(0)) * (end - start) : start;
    juce::Path bgArc, valArc;
    bgArc.addCentredArc(c.x, c.y, radius, radius, 0, start, end, true);
    valArc.addCentredArc(c.x, c.y, radius, radius, 0, juce::jmin(from, angle), juce::jmax(from, angle), true);
    g.setColour(juce::Colours::black.withAlpha(0.6f));
    g.strokePath(bgArc, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setGradientFill(juce::ColourGradient(accentDark, r.getX(), r.getBottom(), accent.brighter(0.2f), r.getRight(), r.getY(), false));
    g.strokePath(valArc, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    // Knob body: dark steel with a white pointer.
    const float body = radius - 5.0f;
    if (body > 3.0f) {
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff5a5d64), c.x - body, c.y - body, juce::Colour(0xff141518), c.x + body, c.y + body, false));
        g.fillEllipse(c.x - body, c.y - body, body * 2, body * 2);
        g.setColour(juce::Colours::black);
        g.drawEllipse(c.x - body, c.y - body, body * 2, body * 2, 1.0f);
        juce::Path ptr;
        ptr.addRoundedRectangle(-1.2f, -body + 1.5f, 2.4f, body * 0.6f, 1.0f);
        g.setColour(s.isEnabled() ? accent2 : textDim);
        g.fillPath(ptr, juce::AffineTransform::rotation(angle).translated(c.x, c.y));
    }
}

void LookAndFeel::drawLinearSlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                   juce::Slider::SliderStyle style, juce::Slider& s) {
    if (style == juce::Slider::LinearVertical) {
        // Console fader: thin black slot, steel cap with a red index line.
        const float cx = static_cast<float>(x) + static_cast<float>(w) * 0.5f;
        g.setColour(juce::Colours::black.withAlpha(0.85f));
        g.fillRoundedRectangle(cx - 2.5f, static_cast<float>(y), 5.0f, static_cast<float>(h), 2.5f);
        g.setColour(outline);
        g.drawRoundedRectangle(cx - 2.5f, static_cast<float>(y), 5.0f, static_cast<float>(h), 2.5f, 1.0f);
        const float capW = juce::jmin(30.0f, static_cast<float>(w) - 2.0f), capH = 34.0f;
        const auto cap = juce::Rectangle<float>(cx - capW * 0.5f, pos - capH * 0.5f, capW, capH);
        g.setColour(juce::Colours::black.withAlpha(0.5f));
        g.fillRoundedRectangle(cap.translated(0, 2), 3.0f);
        juce::ColourGradient grad(juce::Colour(0xff9a9da5), 0, cap.getY(), juce::Colour(0xff3c3e44), 0, cap.getBottom(), false);
        grad.addColour(0.45, juce::Colour(0xffe9e9ec));
        grad.addColour(0.55, juce::Colour(0xff55585f));
        g.setGradientFill(grad);
        g.fillRoundedRectangle(cap, 3.0f);
        g.setColour(juce::Colours::black);
        g.drawRoundedRectangle(cap, 3.0f, 1.0f);
        g.setColour(s.isEnabled() ? accent : textDim);
        g.fillRect(cap.getX() + 2, cap.getCentreY() - 1.0f, cap.getWidth() - 4, 2.0f);
        return;
    }
    if (style != juce::Slider::LinearHorizontal) {
        LookAndFeel_V4::drawLinearSlider(g, x, y, w, h, pos, 0, 0, style, s);
        return;
    }
    const float cy = static_cast<float>(y) + static_cast<float>(h) * 0.5f;
    const float fx = static_cast<float>(x), fw = static_cast<float>(w);
    // Groove: black channel with a grey rim.
    g.setColour(juce::Colours::black.withAlpha(0.75f));
    g.fillRoundedRectangle(fx, cy - 3.0f, fw, 6.0f, 3.0f);
    g.setColour(outline);
    g.drawRoundedRectangle(fx, cy - 3.0f, fw, 6.0f, 3.0f, 1.0f);
    // Fill: dark blood red to bright red.
    if (s.isEnabled()) g.setGradientFill(juce::ColourGradient(accentDark, fx, cy, accent.brighter(0.15f), pos, cy, false));
    else g.setColour(textDim.darker(0.4f));
    g.fillRoundedRectangle(fx + 1.0f, cy - 2.0f, juce::jmax(0.0f, pos - fx - 1.0f), 4.0f, 2.0f);
    // Thumb: steel knob with a red core.
    const auto knob = juce::Rectangle<float>(pos - 7.0f, cy - 7.0f, 14.0f, 14.0f);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xfff4f4f6), knob.getX(), knob.getY(), juce::Colour(0xff6a6d75), knob.getRight(), knob.getBottom(), false));
    g.fillEllipse(knob);
    g.setColour(juce::Colours::black.withAlpha(0.8f));
    g.drawEllipse(knob, 1.0f);
    g.setColour(s.isEnabled() ? accent : textDim);
    g.fillEllipse(knob.reduced(4.5f));
}

juce::Font LookAndFeel::getComboBoxFont(juce::ComboBox&) { return juce::Font(juce::FontOptions(13.0f)); }
juce::Font LookAndFeel::getTextButtonFont(juce::TextButton&, int h) { return juce::Font(juce::FontOptions(juce::jmin(13.0f, static_cast<float>(h) * 0.55f))); }

}  // namespace theme
