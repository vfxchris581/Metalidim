#include "MixerPanel.h"

#include "../src/Theme.h"
#include "ChannelStrip.h"

namespace daw {

MixerPanel::MixerPanel(Session& s) : session(s) {
    title.setFont(juce::FontOptions(13.0f, juce::Font::bold));
    title.setColour(juce::Label::textColourId, theme::accent);
    addAndMakeVisible(title);
    popOutBtn.setTooltip("Open the mixer in its own window (for a second screen)");
    popOutBtn.onClick = [this] { if (onPopOut) onPopOut(); };
    addAndMakeVisible(popOutBtn);
    viewport.setViewedComponent(&holder, false);
    viewport.setScrollBarsShown(false, true);
    addAndMakeVisible(viewport);
    session.addChangeListener(this);
    rebuild();
    startTimerHz(30);
}

MixerPanel::~MixerPanel() { session.removeChangeListener(this); }

void MixerPanel::rebuild() {
    strips.clear();
    for (int i = 0; i < static_cast<int>(session.project.tracks.size()); ++i) {
        strips.push_back(std::make_unique<ChannelStrip>(session, i, StripActions{[this](int t) { if (chooseInstrument) chooseInstrument(t); }, [this](int t, int sl) { if (insertClicked) insertClicked(t, sl); }}));
        holder.addAndMakeVisible(*strips.back());
    }
    strips.push_back(std::make_unique<ChannelStrip>(session, -1, StripActions{[this](int t) { if (chooseInstrument) chooseInstrument(t); }, [this](int t, int sl) { if (insertClicked) insertClicked(t, sl); }}));
    holder.addAndMakeVisible(*strips.back());
    resized();
}

void MixerPanel::changeListenerCallback(juce::ChangeBroadcaster*) {
    if (strips.size() != session.project.tracks.size() + 1) { rebuild(); return; }
    for (auto& s : strips) s->update();
}

void MixerPanel::timerCallback() {
    if (!isVisible()) return;
    for (auto& s : strips) s->updateMeter();
}

void MixerPanel::paint(juce::Graphics& g) { g.fillAll(theme::bg.withAlpha(opaque ? 1.0f : 0.75f)); }

void MixerPanel::resized() {
    auto r = getLocalBounds();
    auto head = r.removeFromTop(30).reduced(8, 4);
    title.setBounds(head.removeFromLeft(100));
    popOutBtn.setVisible(onPopOut != nullptr);
    popOutBtn.setBounds(head.removeFromRight(80));
    viewport.setBounds(r);
    const int w = 112, h = viewport.getHeight() - viewport.getScrollBarThickness();
    holder.setSize(std::max(viewport.getWidth(), static_cast<int>(strips.size()) * w + 16), h);
    for (size_t i = 0; i < strips.size(); ++i) {
        const bool master = i + 1 == strips.size();
        const int x = master ? holder.getWidth() - w - 6 : 6 + static_cast<int>(i) * w;
        strips[i]->setBounds(x, 6, w - 4, h - 12);
    }
}

}  // namespace daw
