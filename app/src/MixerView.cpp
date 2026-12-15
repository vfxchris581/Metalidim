#include "MixerView.h"

#include "PluginProcessor.h"
#include "Theme.h"

using namespace mix;

namespace {

juce::Colour stripColour(int s) {
    switch (s) {
        case Kick: return theme::forGroup(mdm::TrackGroup::Kick);
        case Snare: return theme::forGroup(mdm::TrackGroup::Snare);
        case HiHat: return theme::forGroup(mdm::TrackGroup::HiHat);
        case Ride: case Crash: case China: return theme::forGroup(mdm::TrackGroup::Cymbals);
        case Room: return theme::textDim;
        case Master: return theme::accent;
        default: return theme::forGroup(mdm::TrackGroup::Toms);
    }
}

juce::String fmtDb(double db) { return db <= -59.9 ? juce::String("-inf") : juce::String(db, 1); }
juce::String fmtHz(double hz) { return hz >= 1000 ? juce::String(hz / 1000.0, 1) + "k" : juce::String(juce::roundToInt(hz)); }

// A small rotary knob bound to one mixer parameter.
class Knob : public juce::Component {
public:
    Knob(const juce::String& name, std::atomic<float>& target, double lo, double hi, double def, double mid,
         std::function<juce::String(double)> fmt, const juce::String& tip)
        : value(target), label(name), format(std::move(fmt)) {
        slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        slider.setRange(lo, hi, 0.01);
        if (mid > lo && mid < hi) slider.setSkewFactorFromMidPoint(mid);
        slider.setDoubleClickReturnValue(true, def);
        slider.setPopupDisplayEnabled(true, true, nullptr);
        slider.setTooltip(tip + "  (double-click to reset)");
        slider.textFromValueFunction = [this](double v) { return format(v); };
        slider.onValueChange = [this] { value = static_cast<float>(slider.getValue()); repaint(); };
        addAndMakeVisible(slider);
        sync();
    }
    void sync() {
        if (std::abs(slider.getValue() - value.load()) > 1e-4) slider.setValue(value.load(), juce::dontSendNotification);
        repaint();
    }
    void paint(juce::Graphics& g) override {
        g.setColour(theme::textDim);
        g.setFont(juce::FontOptions(9.5f));
        g.drawText(label, getLocalBounds().removeFromBottom(11), juce::Justification::centred, false);
    }
    void resized() override {
        auto r = getLocalBounds();
        r.removeFromBottom(11);
        slider.setBounds(r.withSizeKeepingCentre(juce::jmin(r.getWidth(), r.getHeight()), juce::jmin(r.getWidth(), r.getHeight())));
    }

private:
    std::atomic<float>& value;
    juce::String label;
    std::function<juce::String(double)> format;
    juce::Slider slider;
};

// Stereo peak meter with peak hold and a gain-reduction bar.
class MeterBar : public juce::Component {
public:
    explicit MeterBar(Meter& m) : meter(m) {}
    void update() {
        const float l = meter.peakL.exchange(0), r = meter.peakR.exchange(0);
        auto toPos = [](float lin) { return lin <= 1e-5f ? 0.0f : juce::jlimit(0.0f, 1.0f, (20.0f * std::log10(lin) + 60.0f) / 66.0f); };
        levelL = std::max(toPos(l), levelL - 0.025f);
        levelR = std::max(toPos(r), levelR - 0.025f);
        if (levelL > holdL || --holdTimeL <= 0) { holdL = levelL; holdTimeL = 45; }
        if (levelR > holdR || --holdTimeR <= 0) { holdR = levelR; holdTimeR = 45; }
        gr = std::max(meter.gr.load(), gr * 0.85f);
        clip = (l > 0.99f || r > 0.99f) ? 60 : std::max(0, clip - 1);
        repaint();
    }
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat();
        g.setColour(juce::Colours::black.withAlpha(0.85f));
        g.fillRoundedRectangle(r, 2);
        auto clipR = r.removeFromTop(5);
        g.setColour(clip > 0 ? theme::accent : theme::panelLight);
        g.fillRect(clipR.reduced(1, 0));
        r.removeFromTop(2);
        auto grArea = r.removeFromRight(4);
        const float w = (r.getWidth() - 1) / 2;
        drawBar(g, {r.getX(), r.getY(), w, r.getHeight()}, levelL, holdL);
        drawBar(g, {r.getX() + w + 1, r.getY(), w, r.getHeight()}, levelR, holdR);
        if (gr > 0.1f) {  // gain reduction grows down from the top, 0..24 dB
            g.setColour(theme::evil);
            g.fillRect(grArea.withHeight(grArea.getHeight() * juce::jmin(1.0f, gr / 24.0f)).reduced(0.5f, 0));
        }
    }

private:
    static void drawBar(juce::Graphics& g, juce::Rectangle<float> r, float level, float hold) {
        const float h = r.getHeight() * level;
        auto bar = r.withTop(r.getBottom() - h);
        juce::ColourGradient grad(juce::Colour(0xff8e8e96), 0, r.getBottom(), theme::accent, 0, r.getY(), false);
        grad.addColour(0.80, juce::Colour(0xffe6e6ea));  // about -6 dBFS
        g.setGradientFill(grad);
        g.fillRect(bar);
        if (hold > 0.01f) {
            g.setColour(theme::accent2);
            g.fillRect(r.getX(), r.getBottom() - r.getHeight() * hold, r.getWidth(), 1.5f);
        }
    }
    Meter& meter;
    float levelL = 0, levelR = 0, holdL = 0, holdR = 0, gr = 0;
    int holdTimeL = 0, holdTimeR = 0, clip = 0;
};

}  // namespace

class MixerView::Strip : public juce::Component {
public:
    Strip(MetalidimProcessor& p, int index) : s(index), params(p.mixer.params[static_cast<size_t>(index)]), meterBar(p.mixer.meters[static_cast<size_t>(index)]) {
        auto& q = params;
        auto db = [](double v) { return fmtDb(v) + " dB"; };
        auto pct = [](double v) { return juce::String(juce::roundToInt(v * 100)) + "%"; };
        if (s < kInputs) {
            add("HPF", q.hpf, 20, 1000, 20, 120, [](double v) { return v <= 20.5 ? juce::String("Off") : fmtHz(v) + " Hz"; }, "High-pass filter: removes low rumble below this frequency");
            add("Gate", q.gate, -80, 0, -80, -40, [](double v) { return v <= -79.5 ? juce::String("Off") : juce::String(v, 0) + " dB"; }, "Noise gate threshold: closes between hits to cut bleed and ringing");
            add("Low", q.low, -15, 15, 0, 0, db, "Low shelf at 100 Hz");
            add("High", q.high, -15, 15, 0, 0, db, "High shelf at 8 kHz");
            add("Mid", q.mid, -15, 15, 0, 0, db, "Mid bell (cut boxiness, boost attack)");
            add("Freq", q.midFreq, 100, 10000, 1000, 1000, [](double v) { return fmtHz(v) + " Hz"; }, "Mid bell frequency");
            add("Comp", q.comp, 0, 1, 0, 0.5, pct, "Compressor amount: lower threshold and higher ratio, with automatic make-up gain");
            add("Room", q.send, -60, 6, 0, -12, db, "Room reverb send (post-fader)");
            add("Pan", q.pan, -1, 1, 0, 0, [](double v) { return std::abs(v) < 0.01 ? juce::String("C") : (v < 0 ? "L" : "R") + juce::String(juce::roundToInt(std::abs(v) * 100)); }, "Pan");
        } else if (s == Room) {
            add("Size", q.send, 0, 1, 0.32, 0.5, pct, "Room size");
            add("Damp", q.damp, 0, 1, 0.55, 0.5, pct, "High-frequency damping of the room");
            add("Low", q.low, -15, 15, 0, 0, db, "Low shelf at 100 Hz on the room return");
            add("High", q.high, -15, 15, 0, 0, db, "High shelf at 8 kHz on the room return");
            add("HPF", q.hpf, 20, 1000, 20, 120, [](double v) { return v <= 20.5 ? juce::String("Off") : fmtHz(v) + " Hz"; }, "High-pass filter on the room return");
            add("Pan", q.pan, -1, 1, 0, 0, [](double v) { return std::abs(v) < 0.01 ? juce::String("C") : (v < 0 ? "L" : "R") + juce::String(juce::roundToInt(std::abs(v) * 100)); }, "Balance");
        } else {
            add("Glue", q.comp, 0, 1, 0, 0.5, pct, "Bus compressor that glues the kit together (2.5:1, slow attack)");
        }
        if (s != Master) {
            setupToggle(mute, "M", theme::accent, "Mute", [this] { params.mute = mute.getToggleState(); });
            setupToggle(solo, "S", theme::evil, "Solo", [this] { params.solo = solo.getToggleState(); });
        } else {
            setupToggle(mute, "M", theme::accent, "Mute the master", [this] { params.mute = mute.getToggleState(); });
        }
        if (s < kInputs) setupToggle(phase, juce::String::fromUTF8("\xc3\x98"), theme::accent2.darker(0.4f), "Invert polarity", [this] { params.phase = phase.getToggleState(); });

        fader.setSliderStyle(juce::Slider::LinearVertical);
        fader.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        fader.setRange(-60, 12, 0.1);
        fader.setSkewFactorFromMidPoint(-12);
        fader.setDoubleClickReturnValue(true, s == Room ? -15.0 : 0.0);
        fader.setTooltip("Fader (double-click for the default)");
        fader.onValueChange = [this] { params.fader = static_cast<float>(fader.getValue()); readout.setText(fmtDb(fader.getValue()), juce::dontSendNotification); };
        addAndMakeVisible(fader);
        addAndMakeVisible(meterBar);
        readout.setJustificationType(juce::Justification::centred);
        readout.setFont(juce::FontOptions(11.0f));
        readout.setColour(juce::Label::backgroundColourId, juce::Colours::black.withAlpha(0.6f));
        readout.setColour(juce::Label::textColourId, theme::text);
        addAndMakeVisible(readout);
        sync();
    }

    void sync() {
        for (auto& k : knobs) k->sync();
        mute.setToggleState(params.mute.load(), juce::dontSendNotification);
        solo.setToggleState(params.solo.load(), juce::dontSendNotification);
        phase.setToggleState(params.phase.load(), juce::dontSendNotification);
        if (std::abs(fader.getValue() - params.fader.load()) > 1e-3) fader.setValue(params.fader.load(), juce::dontSendNotification);
        readout.setText(fmtDb(fader.getValue()), juce::dontSendNotification);
    }
    void updateMeter() { meterBar.update(); }

    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat().reduced(1.5f, 0);
        g.setColour((s == Master ? theme::panelLight : theme::panel).withAlpha(0.86f));
        g.fillRoundedRectangle(r, 4);
        g.setColour(theme::outline);
        g.drawRoundedRectangle(r, 4, 1);
        auto head = r.removeFromTop(22);
        g.setColour(stripColour(s));
        g.fillRect(head.removeFromTop(3).reduced(4, 0));
        g.setColour(theme::text);
        g.setFont(juce::FontOptions(11.5f, juce::Font::bold));
        g.drawText(stripName(s), head, juce::Justification::centred, true);
        // Fader scale.
        if (!scale.isEmpty()) {
            g.setFont(juce::FontOptions(8.5f));
            for (double d : {12.0, 6.0, 0.0, -6.0, -12.0, -24.0, -40.0, -60.0}) {
                const float y = static_cast<float>(fader.getY()) + static_cast<float>(fader.getPositionOfValue(d));
                g.setColour(std::abs(d) < 0.01 ? theme::text : theme::textDim);
                g.drawText(d <= -60 ? juce::String("-inf") : juce::String(static_cast<int>(d)), scale.withY(static_cast<int>(y) - 5).withHeight(10), juce::Justification::centredRight);
            }
        }
    }

    void resized() override {
        auto r = getLocalBounds().reduced(4, 0);
        r.removeFromTop(24);
        const int kw = r.getWidth() / 2, kh = 44;
        size_t i = 0;
        auto row = [&](bool single) {
            auto line = r.removeFromTop(kh);
            if (single) { if (i < knobs.size()) knobs[i++]->setBounds(line.withSizeKeepingCentre(kw, kh)); return; }
            if (i < knobs.size()) knobs[i++]->setBounds(line.removeFromLeft(kw));
            if (i < knobs.size()) knobs[i++]->setBounds(line);
        };
        if (s < kInputs) { row(false); row(false); row(false); row(false); row(true); }
        else if (s == Room) { row(false); row(false); row(false); r.removeFromTop(kh * 2); }
        else { row(true); r.removeFromTop(kh * 4); }
        r.removeFromTop(4);
        auto btns = r.removeFromTop(20);
        const int nb = s < kInputs ? 3 : (s == Room ? 2 : 1);
        const int bw = btns.getWidth() / nb;
        if (s != Master) { mute.setBounds(btns.removeFromLeft(bw).reduced(1, 0)); solo.setBounds(btns.removeFromLeft(bw).reduced(1, 0)); }
        else mute.setBounds(btns.withSizeKeepingCentre(bw - 2 > 40 ? 40 : bw - 2, 20));
        if (s < kInputs) phase.setBounds(btns.reduced(1, 0));
        r.removeFromTop(6);
        readout.setBounds(r.removeFromBottom(18).reduced(2, 0));
        r.removeFromBottom(6);
        auto meterArea = r.removeFromRight(14);
        meterBar.setBounds(meterArea);
        r.removeFromRight(2);
        scale = r.removeFromLeft(18);
        fader.setBounds(r);
    }

private:
    void add(const juce::String& n, std::atomic<float>& v, double lo, double hi, double def, double mid,
             std::function<juce::String(double)> fmt, const juce::String& tip) {
        knobs.push_back(std::make_unique<Knob>(n, v, lo, hi, def, mid, std::move(fmt), tip));
        addAndMakeVisible(*knobs.back());
    }
    void setupToggle(juce::TextButton& b, const juce::String& text, juce::Colour on, const juce::String& tip, std::function<void()> click) {
        b.setButtonText(text);
        b.setClickingTogglesState(true);
        b.setColour(juce::TextButton::buttonOnColourId, on);
        b.setColour(juce::TextButton::textColourOnId, on == theme::accent2.darker(0.4f) ? juce::Colours::black : juce::Colours::white);
        b.setTooltip(tip);
        b.onClick = std::move(click);
        addAndMakeVisible(b);
    }

    int s;
    StripParams& params;
    std::vector<std::unique_ptr<Knob>> knobs;
    juce::TextButton mute, solo, phase;
    juce::Slider fader;
    MeterBar meterBar;
    juce::Label readout;
    juce::Rectangle<int> scale;
};

MixerView::MixerView(MetalidimProcessor& p) : proc(p) {
    title.setFont(juce::FontOptions(15.0f, juce::Font::bold));
    title.setColour(juce::Label::textColourId, theme::accent);
    addAndMakeVisible(title);
    note.setText("Mixes Metalidim's preview kit (built-in or your samples). MIDI sent to your drum library is not affected.", juce::dontSendNotification);
    note.setColour(juce::Label::textColourId, theme::textDim);
    note.setFont(juce::FontOptions(11.0f));
    addAndMakeVisible(note);
    resetBtn.setTooltip("Flat console: every fader at 0 dB, no EQ or dynamics");
    resetBtn.onClick = [this] { proc.mixer.resetToDefaults(); syncFromParams(); };
    metalBtn.setTooltip("Starting point for metal: gated, compressed kick/snare/toms, scooped mids, bright attack, bigger room, bus glue");
    metalBtn.onClick = [this] { proc.mixer.loadMetalPreset(); syncFromParams(); };
    addAndMakeVisible(resetBtn);
    addAndMakeVisible(metalBtn);
    for (int s = 0; s < kStrips; ++s) {
        strips.push_back(std::make_unique<Strip>(p, s));
        addAndMakeVisible(*strips.back());
    }
    startTimerHz(30);
}

MixerView::~MixerView() = default;

void MixerView::syncFromParams() {
    for (auto& s : strips) s->sync();
}

void MixerView::timerCallback() {
    if (!isVisible()) return;
    for (auto& s : strips) s->updateMeter();
}

void MixerView::paint(juce::Graphics& g) {
    g.setColour(theme::bg.withAlpha(0.97f));
    g.fillRect(getLocalBounds());
    g.setColour(theme::outline);
    g.fillRect(0, 0, getWidth(), 1);
}

void MixerView::resized() {
    auto r = getLocalBounds().reduced(8, 6);
    auto head = r.removeFromTop(26);
    title.setBounds(head.removeFromLeft(70));
    metalBtn.setBounds(head.removeFromRight(96));
    head.removeFromRight(6);
    resetBtn.setBounds(head.removeFromRight(70));
    head.removeFromRight(10);
    note.setBounds(head);
    r.removeFromTop(6);
    const int gap = 8;  // separates the inputs from the room and master
    const int w = (r.getWidth() - 2 * gap) / kStrips;
    for (int s = 0; s < kStrips; ++s) {
        if (s == Room || s == Master) r.removeFromLeft(gap);
        strips[static_cast<size_t>(s)]->setBounds(r.removeFromLeft(w));
    }
}
