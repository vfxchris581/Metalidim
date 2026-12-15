#include "MixerPanel.h"

#include "../src/Theme.h"

namespace daw {

namespace {
juce::String fmtDb(double v) { return v <= -59.9 ? juce::String("-inf") : juce::String(v, 1); }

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
}  // namespace

class MixerPanel::Strip : public juce::Component {
public:
    Strip(MixerPanel& o, int index) : owner(o), session(o.session), ti(index),
        meter(index < 0 ? o.session.project.masterRuntime : o.session.project.tracks[static_cast<size_t>(index)].runtime) {
        auto* t = session.track(ti);
        name.setText(t ? t->name : juce::String("Master"), juce::dontSendNotification);
        name.setJustificationType(juce::Justification::centred);
        name.setFont(juce::FontOptions(12.0f, juce::Font::bold));
        addAndMakeVisible(name);
        if (t && t->type != TrackType::Audio) {
            instrument.onClick = [this] { if (owner.chooseInstrument) owner.chooseInstrument(ti); };
            addAndMakeVisible(instrument);
        }
        for (int i = 0; i < kMaxInserts; ++i) {
            auto b = std::make_unique<juce::TextButton>();
            b->onClick = [this, i] { if (owner.insertClicked) owner.insertClicked(ti, i); };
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
            readout.setText(fmtDb(fader.getValue()), juce::dontSendNotification);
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
        readout.setText(fmtDb(db), juce::dontSendNotification);
        if (t) {
            pan.setValue(t->pan, juce::dontSendNotification);
            mute.setToggleState(t->mute, juce::dontSendNotification);
            solo.setToggleState(t->solo, juce::dontSendNotification);
            arm.setToggleState(t->arm, juce::dontSendNotification);
        }
        repaint();
    }
    void updateMeter() { meter.update(); }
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
    MixerPanel& owner;
    Session& session;
    int ti;
    juce::Label name, readout;
    juce::TextButton instrument, mute, solo, arm;
    std::vector<std::unique_ptr<juce::TextButton>> inserts;
    juce::Slider pan, fader;
    Meter meter;
    juce::Rectangle<int> insertLabel;
};

MixerPanel::MixerPanel(Session& s) : session(s) {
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
        strips.push_back(std::make_unique<Strip>(*this, i));
        holder.addAndMakeVisible(*strips.back());
    }
    strips.push_back(std::make_unique<Strip>(*this, -1));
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

void MixerPanel::paint(juce::Graphics& g) { g.fillAll(theme::bg.withAlpha(0.75f)); }

void MixerPanel::resized() {
    viewport.setBounds(getLocalBounds());
    const int w = 112, h = viewport.getHeight() - viewport.getScrollBarThickness();
    holder.setSize(std::max(viewport.getWidth(), static_cast<int>(strips.size()) * w + 16), h);
    for (size_t i = 0; i < strips.size(); ++i) {
        const bool master = i + 1 == strips.size();
        const int x = master ? holder.getWidth() - w - 6 : 6 + static_cast<int>(i) * w;
        strips[i]->setBounds(x, 6, w - 4, h - 12);
    }
}

}  // namespace daw
