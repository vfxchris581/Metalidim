#pragma once
#include <juce_gui_extra/juce_gui_extra.h>

#include "../src/Theme.h"
#include "Session.h"

namespace daw {

namespace stripdetail {
inline juce::String fmtDb(double v) { return v <= -59.9 ? juce::String("-inf") : juce::String(v, 1); }

class Meter : public juce::Component {
public:
    explicit Meter(std::shared_ptr<TrackRuntime> r) : rt(std::move(r)) {}
    void update() {
        if (!rt) return;
        auto pos = [](float lin) { return lin <= 1e-5f ? 0.0f : juce::jlimit(0.0f, 1.0f, (20.0f * std::log10(lin) + 60.0f) / 66.0f); };
        const float l = rt->peakL.exchange(0), r = rt->peakR.exchange(0);
        lv = std::max(pos(l), lv - 0.03f);
        rv = std::max(pos(r), rv - 0.03f);
        if (l > 1.0f || r > 1.0f) clip = 90;
        else if (clip > 0) --clip;
        repaint();
    }
    void paint(juce::Graphics& g) override {
        auto b = getLocalBounds().toFloat();
        g.setColour(juce::Colours::black.withAlpha(0.85f));
        g.fillRoundedRectangle(b, 2);
        g.setColour(clip > 0 ? theme::accent : theme::panelLight);
        g.fillRect(b.removeFromTop(5).reduced(1, 0));
        b.removeFromTop(2);
        const float w = (b.getWidth() - 1) / 2;
        for (int c = 0; c < 2; ++c) {
            const float v = c == 0 ? lv : rv;
            auto r = juce::Rectangle<float>(b.getX() + c * (w + 1), b.getY(), w, b.getHeight());
            juce::ColourGradient gr(juce::Colour(0xff8e8e96), 0, r.getBottom(), theme::accent, 0, r.getY(), false);
            gr.addColour(0.8, juce::Colour(0xffe6e6ea));
            g.setGradientFill(gr);
            g.fillRect(r.withTop(r.getBottom() - r.getHeight() * v));
        }
    }

private:
    std::shared_ptr<TrackRuntime> rt;
    float lv = 0, rv = 0;
    int clip = 0;
};
}  // namespace stripdetail


// A channel strip for one track (or the master, index -1): instrument slot, eight insert slots,
// pan, fader, meter, mute/solo/arm. Used by the mixer and next to every editor.
struct StripActions {
    std::function<void(int track)> chooseInstrument;
    std::function<void(int track, int slot)> insertClicked;
};

class ChannelStrip : public juce::Component {
public:
    ChannelStrip(Session& s, int index, StripActions a) : actions(std::move(a)), session(s), ti(index),
        meter(index < 0 ? s.project.masterRuntime : s.project.tracks[static_cast<size_t>(index)].runtime) {
        auto* t = session.track(ti);
        name.setText(t ? t->name : juce::String("Master"), juce::dontSendNotification);
        name.setJustificationType(juce::Justification::centred);
        name.setFont(juce::FontOptions(12.0f, juce::Font::bold));
        addAndMakeVisible(name);
        if (t && t->type != TrackType::Audio) {
            instrument.onClick = [this] { if (actions.chooseInstrument) actions.chooseInstrument(ti); };
            addAndMakeVisible(instrument);
        }
        for (int i = 0; i < kMaxInserts; ++i) {
            auto b = std::make_unique<juce::TextButton>();
            b->onClick = [this, i] { if (actions.insertClicked) actions.insertClicked(ti, i); };
            addAndMakeVisible(*b);
            inserts.push_back(std::move(b));
        }
        pan.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        pan.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        pan.setRange(-1, 1, 0.01);
        pan.setDoubleClickReturnValue(true, 0);
        pan.setPopupDisplayEnabled(true, true, nullptr);
        pan.textFromValueFunction = [](double v) { return std::abs(v) < 0.01 ? juce::String("C") : (v < 0 ? "L" : "R") + juce::String(juce::roundToInt(std::abs(v) * 100)); };
        pan.onValueChange = [this] { if (auto* tr = session.track(ti)) { tr->pan = static_cast<float>(pan.getValue()); session.changed(); } };
        if (t) addAndMakeVisible(pan);
        fader.setSliderStyle(juce::Slider::LinearVertical);
        fader.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        fader.setRange(-60, 12, 0.1);
        fader.setSkewFactorFromMidPoint(-12);
        fader.setDoubleClickReturnValue(true, 0);
        fader.onValueChange = [this] {
            if (auto* tr = session.track(ti)) tr->volumeDb = static_cast<float>(fader.getValue());
            else session.project.masterDb = static_cast<float>(fader.getValue());
            readout.setText(stripdetail::fmtDb(fader.getValue()), juce::dontSendNotification);
            session.changed();
        };
        addAndMakeVisible(fader);
        addAndMakeVisible(meter);
        readout.setJustificationType(juce::Justification::centred);
        readout.setColour(juce::Label::backgroundColourId, juce::Colours::black.withAlpha(0.6f));
        addAndMakeVisible(readout);
        auto toggle = [this](juce::TextButton& b, const juce::String& txt, juce::Colour on, std::function<void(Track&, bool)> fn) {
            b.setButtonText(txt);
            b.setClickingTogglesState(true);
            b.setColour(juce::TextButton::buttonOnColourId, on);
            b.onClick = [this, &b, fn] { if (auto* tr = session.track(ti)) { fn(*tr, b.getToggleState()); session.changed(); } };
            addAndMakeVisible(b);
        };
        if (t) {
            toggle(mute, "M", theme::accent, [](Track& x, bool v) { x.mute = v; });
            toggle(solo, "S", theme::evil, [](Track& x, bool v) { x.solo = v; });
            toggle(arm, "R", juce::Colour(0xffff2a2a), [](Track& x, bool v) { x.arm = v; });
        }
        update();
    }
    void update() {
        auto* t = session.track(ti);
        if (t) name.setText(t->name, juce::dontSendNotification);
        if (t && t->type != TrackType::Audio) {
            const auto txt = t->instrument ? t->instrument->name : (t->type == TrackType::Drums ? juce::String("Metalidim kit") : juce::String("No instrument"));
            instrument.setButtonText(txt);
            instrument.setTooltip("Instrument: " + txt);
        }
        auto* list = session.insertsOf(ti);
        for (int i = 0; i < kMaxInserts; ++i) {
            auto& b = *inserts[static_cast<size_t>(i)];
            if (list && i < static_cast<int>(list->size())) {
                const auto& d = (*list)[static_cast<size_t>(i)];
                b.setButtonText(d->missing.isNotEmpty() ? "! " + d->name : d->name);
                b.setColour(juce::TextButton::buttonColourId, d->bypass ? theme::panel : theme::accentDark);
                b.setTooltip(d->name + (d->bypass ? " (bypassed)" : "") + ": click for options");
                b.setVisible(true);
            } else {
                const bool firstEmpty = list && i == static_cast<int>(list->size());
                b.setButtonText(firstEmpty ? "+ Insert" : "");
                b.setColour(juce::TextButton::buttonColourId, theme::panelLight.withAlpha(0.5f));
                b.setTooltip("Add a VST3 effect");
                b.setVisible(firstEmpty || i < 4);
                b.setEnabled(firstEmpty);
            }
        }
        const float db = t ? t->volumeDb : session.project.masterDb;
        fader.setValue(db, juce::dontSendNotification);
        readout.setText(stripdetail::fmtDb(db), juce::dontSendNotification);
        if (t) {
            pan.setValue(t->pan, juce::dontSendNotification);
            mute.setToggleState(t->mute, juce::dontSendNotification);
            solo.setToggleState(t->solo, juce::dontSendNotification);
            arm.setToggleState(t->arm, juce::dontSendNotification);
        }
        repaint();
    }
    void updateMeter() { meter.update(); }
    int trackIndex() const { return ti; }
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat().reduced(2, 0);
        g.setColour((ti < 0 ? theme::panelLight : theme::panel).withAlpha(0.9f));
        g.fillRoundedRectangle(r, 4);
        g.setColour(theme::outline);
        g.drawRoundedRectangle(r, 4, 1);
        auto* t = session.track(ti);
        g.setColour(t ? t->colour : theme::accent);
        g.fillRect(r.removeFromTop(3).reduced(5, 0));
        g.setColour(theme::textDim);
        g.setFont(juce::FontOptions(9.0f));
        g.drawText("INSERTS", insertLabel, juce::Justification::centredLeft);
    }
    void resized() override {
        auto r = getLocalBounds().reduced(7, 6);
        name.setBounds(r.removeFromTop(20));
        r.removeFromTop(3);
        if (instrument.isVisible()) instrument.setBounds(r.removeFromTop(22));
        else r.removeFromTop(22);
        r.removeFromTop(4);
        insertLabel = r.removeFromTop(12);
        for (auto& b : inserts) { b->setBounds(r.removeFromTop(19)); r.removeFromTop(2); }
        r.removeFromTop(4);
        if (pan.isVisible()) pan.setBounds(r.removeFromTop(40).withSizeKeepingCentre(40, 40));
        else r.removeFromTop(40);
        r.removeFromTop(4);
        auto btns = r.removeFromTop(20);
        if (mute.isVisible()) {
            const int w = btns.getWidth() / 3;
            mute.setBounds(btns.removeFromLeft(w).reduced(1, 0));
            solo.setBounds(btns.removeFromLeft(w).reduced(1, 0));
            arm.setBounds(btns.reduced(1, 0));
        }
        r.removeFromTop(6);
        readout.setBounds(r.removeFromBottom(18));
        r.removeFromBottom(4);
        meter.setBounds(r.removeFromRight(14));
        r.removeFromRight(4);
        fader.setBounds(r);
    }

private:
    StripActions actions;
    Session& session;
    int ti;
    juce::Label name, readout;
    juce::TextButton instrument, mute, solo, arm;
    std::vector<std::unique_ptr<juce::TextButton>> inserts;
    juce::Slider pan, fader;
    stripdetail::Meter meter;
    juce::Rectangle<int> insertLabel;
};


}  // namespace daw
