#include "ArrangeView.h"

#include "../src/PluginProcessor.h"
#include "../src/Theme.h"

namespace daw {

namespace {
double snapBeat(double b, double snap) { return snap > 0 ? std::round(b / snap) * snap : b; }
bool compatible(TrackType a, TrackType b) { return (a == TrackType::Audio) == (b == TrackType::Audio); }
}  // namespace

// ------------------------------------------------------------------------------------- Ruler

class ArrangeView::Ruler : public juce::Component {
public:
    Ruler(Session& s, ArrangeState& st) : session(s), state(st) {}
    double beatAt(float x) const { return state.scroll + x / state.pxPerBeat; }
    float xOf(double beat) const { return static_cast<float>((beat - state.scroll) * state.pxPerBeat); }

    void paint(juce::Graphics& g) override {
        g.fillAll(theme::panel.withAlpha(0.92f));
        const auto& p = session.project;
        if (p.loop || dragLoop) {
            g.setColour((p.loop ? theme::accent : theme::textDim).withAlpha(0.35f));
            g.fillRect(juce::Rectangle<float>(xOf(p.loopStart), getHeight() * 0.5f, xOf(p.loopEnd) - xOf(p.loopStart), getHeight() * 0.5f));
        }
        const double bar = p.beatsPerBar();
        const double first = std::floor(state.scroll / bar) * bar;
        g.setFont(juce::FontOptions(11.0f));
        const int step = state.pxPerBeat * bar < 40 ? (state.pxPerBeat * bar < 12 ? 8 : 4) : 1;
        int barIndex = static_cast<int>(std::llround(first / bar));
        for (double b = first; xOf(b) < getWidth(); b += bar, ++barIndex) {
            const float x = xOf(b);
            if (barIndex % step == 0) {
                g.setColour(theme::text);
                g.fillRect(x, 0.0f, 1.0f, static_cast<float>(getHeight()));
                g.drawText(juce::String(barIndex + 1), static_cast<int>(x) + 4, 1, 40, 14, juce::Justification::left);
            }
            if (state.pxPerBeat >= 10) {
                g.setColour(theme::textDim.withAlpha(0.6f));
                for (int k = 1; k < static_cast<int>(bar); ++k) g.fillRect(xOf(b + k), getHeight() - 7.0f, 1.0f, 7.0f);
            }
        }
        const float px = xOf(session.engine.positionBeats());
        g.setColour(theme::accent2);
        juce::Path tri;
        tri.addTriangle(px - 6, 0, px + 6, 0, px, 10);
        g.fillPath(tri);
        g.fillRect(px, 0.0f, 1.5f, static_cast<float>(getHeight()));
        g.setColour(theme::outline);
        g.fillRect(0, getHeight() - 1, getWidth(), 1);
    }
    void mouseDown(const juce::MouseEvent& e) override {
        start = snapBeat(std::max(0.0, beatAt(static_cast<float>(e.x))), state.snapOn ? state.snap : 0.0);
        dragLoop = e.y > getHeight() / 2;
        if (!dragLoop) session.engine.locate(start);
        repaint();
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        const double b = snapBeat(std::max(0.0, beatAt(static_cast<float>(e.x))), state.snapOn ? state.snap : 0.0);
        if (dragLoop) {
            if (std::abs(b - start) < 1e-6) return;
            session.project.loopStart = std::min(start, b);
            session.project.loopEnd = std::max(start, b);
            session.project.loop = true;
            session.changed();
        } else {
            session.engine.locate(b);
        }
        repaint();
    }
    void mouseUp(const juce::MouseEvent&) override { dragLoop = false; repaint(); }
    void mouseDoubleClick(const juce::MouseEvent& e) override {
        if (e.y > getHeight() / 2) { session.project.loop = !session.project.loop; session.changed(); }
    }

private:
    Session& session;
    ArrangeState& state;
    double start = 0;
    bool dragLoop = false;
};

// ------------------------------------------------------------------------------------ Header

class ArrangeView::Header : public juce::Component {
public:
    Header(Session& s, ArrangeState& st, int index) : session(s), state(st), ti(index) {
        name.setEditable(false, true, false);
        name.setFont(juce::FontOptions(13.0f, juce::Font::bold));
        name.setColour(juce::Label::textColourId, theme::text);
        name.onTextChange = [this] {
            if (auto* t = session.track(ti)) { session.checkpoint("Rename"); t->name = name.getText(); session.changed(); }
        };
        addAndMakeVisible(name);
        type.setFont(juce::FontOptions(10.0f));
        type.setColour(juce::Label::textColourId, theme::textDim);
        addAndMakeVisible(type);
        auto toggle = [this](juce::TextButton& b, const juce::String& text, juce::Colour on, const juce::String& tip, std::function<void(Track&, bool)> fn) {
            b.setButtonText(text);
            b.setClickingTogglesState(true);
            b.setColour(juce::TextButton::buttonOnColourId, on);
            b.setTooltip(tip);
            b.onClick = [this, &b, fn] { if (auto* t = session.track(ti)) { fn(*t, b.getToggleState()); session.changed(); } };
            addAndMakeVisible(b);
        };
        toggle(mute, "M", theme::accent, "Mute", [](Track& t, bool v) { t.mute = v; });
        toggle(solo, "S", theme::evil, "Solo", [](Track& t, bool v) { t.solo = v; });
        toggle(arm, "R", juce::Colour(0xffff2a2a), "Arm for recording", [](Track& t, bool v) { t.arm = v; });
        toggle(mon, "I", theme::accent2.darker(0.3f), "Input monitoring (hear the input / MIDI keyboard)", [](Track& t, bool v) { t.monitor = v; });
        toggle(gen, "GEN", theme::accent, "Drum generator on (plays the generated song)", [](Track& t, bool v) { t.generatorOn = v; });
        mon.setColour(juce::TextButton::textColourOnId, juce::Colours::black);
        volume.setSliderStyle(juce::Slider::LinearHorizontal);
        volume.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        volume.setRange(-60, 6, 0.1);
        volume.setSkewFactorFromMidPoint(-12);
        volume.setDoubleClickReturnValue(true, 0);
        volume.setPopupDisplayEnabled(true, true, nullptr);
        volume.textFromValueFunction = [](double v) { return v <= -59.9 ? juce::String("-inf dB") : juce::String(v, 1) + " dB"; };
        volume.onValueChange = [this] { if (auto* t = session.track(ti)) { t->volumeDb = static_cast<float>(volume.getValue()); session.changed(); } };
        addAndMakeVisible(volume);
        instrument.onClick = [this] { if (state.chooseInstrument) state.chooseInstrument(ti); };
        addAndMakeVisible(instrument);
        menu.setButtonText(juce::String::fromUTF8("\xe2\x89\xa1"));
        menu.setTooltip("Track menu");
        menu.onClick = [this] { if (state.trackMenu) state.trackMenu(ti); };
        addAndMakeVisible(menu);
        update();
    }
    void update() {
        auto* t = session.track(ti);
        if (!t) return;
        name.setText(t->name, juce::dontSendNotification);
        type.setText(juce::String(trackTypeName(t->type)).toUpperCase(), juce::dontSendNotification);
        mute.setToggleState(t->mute, juce::dontSendNotification);
        solo.setToggleState(t->solo, juce::dontSendNotification);
        arm.setToggleState(t->arm, juce::dontSendNotification);
        mon.setToggleState(t->monitor, juce::dontSendNotification);
        gen.setToggleState(t->generatorOn, juce::dontSendNotification);
        gen.setVisible(t->type == TrackType::Drums);
        volume.setValue(t->volumeDb, juce::dontSendNotification);
        instrument.setVisible(t->type != TrackType::Audio);
        juce::String inst = t->instrument ? (t->instrument->missing.isNotEmpty() ? "Missing: " + t->instrument->name : t->instrument->name)
                                          : (t->type == TrackType::Drums ? juce::String("Metalidim kit") : juce::String("No instrument"));
        instrument.setButtonText(inst);
        instrument.setTooltip("Instrument: " + inst + " (click to change)");
        repaint();
    }
    void paint(juce::Graphics& g) override {
        auto* t = session.track(ti);
        const bool sel = state.selTrack == ti;
        g.setColour((sel ? theme::panelLight : theme::panel).withAlpha(0.94f));
        g.fillRect(getLocalBounds());
        if (t) { g.setColour(t->colour); g.fillRect(0, 0, 4, getHeight()); }
        g.setColour(theme::outline);
        g.fillRect(0, getHeight() - 1, getWidth(), 1);
        g.fillRect(getWidth() - 1, 0, 1, getHeight());
    }
    void resized() override {
        auto r = getLocalBounds().reduced(8, 5).withTrimmedLeft(2);
        auto top = r.removeFromTop(20);
        menu.setBounds(top.removeFromRight(24));
        type.setBounds(top.removeFromRight(48));
        name.setBounds(top);
        r.removeFromTop(4);
        auto row = r.removeFromTop(20);
        for (auto* b : {&mute, &solo, &arm, &mon}) { b->setBounds(row.removeFromLeft(24)); row.removeFromLeft(3); }
        if (gen.isVisible()) { gen.setBounds(row.removeFromLeft(38)); row.removeFromLeft(3); }
        volume.setBounds(row);
        r.removeFromTop(4);
        instrument.setBounds(r.removeFromTop(20));
    }
    void mouseDown(const juce::MouseEvent& e) override {
        state.selTrack = ti;
        if (e.mods.isPopupMenu() && state.trackMenu) state.trackMenu(ti);
        if (state.repaintAll) state.repaintAll();
    }

private:
    Session& session;
    ArrangeState& state;
    int ti;
    juce::Label name, type;
    juce::TextButton mute, solo, arm, mon, gen, instrument, menu;
    juce::Slider volume;
};

// ----------------------------------------------------------------------------------- Content

class ArrangeView::Content : public juce::Component, public juce::FileDragAndDropTarget {
public:
    Content(Session& s, ArrangeState& st) : session(s), state(st) { setWantsKeyboardFocus(true); }

    void rebuild() {
        const int n = static_cast<int>(session.project.tracks.size());
        if (static_cast<int>(headers.size()) != n) {
            headers.clear();
            for (int i = 0; i < n; ++i) {
                headers.push_back(std::make_unique<Header>(session, state, i));
                addAndMakeVisible(*headers.back());
            }
            resized();
        }
        for (auto& h : headers) h->update();
        // Drop selections that no longer exist.
        auto& sel = state.selection;
        sel.erase(std::remove_if(sel.begin(), sel.end(), [&](const auto& p) { return session.clipAt(p.first, p.second) == nullptr; }), sel.end());
        if (session.clipAt(state.selTrack, state.selClip) == nullptr) state.selClip = -1;
        repaint();
    }
    void resized() override {
        for (size_t i = 0; i < headers.size(); ++i) headers[i]->setBounds(0, static_cast<int>(i) * kRowH, kHeaderW, kRowH);
    }
    float xOf(double beat) const { return kHeaderW + static_cast<float>((beat - state.scroll) * state.pxPerBeat); }
    double beatAt(float x) const { return state.scroll + (x - kHeaderW) / state.pxPerBeat; }
    int rowAt(int y) const { return y / kRowH; }
    double snapValue(bool bypass) const { return bypass || !state.snapOn ? 0.0 : state.snap; }

    juce::Rectangle<float> clipRect(int ti, const Clip& c) const {
        const float x0 = xOf(c.start), x1 = xOf(c.end());
        return {x0, static_cast<float>(ti * kRowH + 3), std::max(4.0f, x1 - x0), static_cast<float>(kRowH - 7)};
    }
    bool isSelected(int ti, int ci) const {
        if (ti == state.selTrack && ci == state.selClip) return true;
        return std::find(state.selection.begin(), state.selection.end(), std::make_pair(ti, ci)) != state.selection.end();
    }

    // ------------------------------------------------------------------ painting
    void paint(juce::Graphics& g) override {
        const auto& p = session.project;
        const int n = static_cast<int>(p.tracks.size());
        auto lanes = getLocalBounds().withTrimmedLeft(kHeaderW);
        g.saveState();
        g.reduceClipRegion(lanes);
        for (int i = 0; i < n; ++i) {
            g.setColour((i == state.selTrack ? theme::panelLight : (i % 2 ? theme::panel : theme::bg)).withAlpha(i == state.selTrack ? 0.55f : 0.42f));
            g.fillRect(kHeaderW, i * kRowH, getWidth() - kHeaderW, kRowH);
        }
        const double bar = p.beatsPerBar();
        const double gridStep = state.snapOn && state.snap > 0 && state.snap * state.pxPerBeat >= 6 ? state.snap : 1.0;
        for (double b = std::floor(state.scroll / bar) * bar; xOf(b) < getWidth(); b += gridStep) {
            const bool isBar = std::abs(std::fmod(b + 1e-9, bar)) < 1e-6;
            const bool isBeat = std::abs(b - std::round(b)) < 1e-6;
            if (!isBar && state.pxPerBeat < 10) continue;
            g.setColour(isBar ? theme::gridBar.withAlpha(0.8f) : isBeat ? theme::gridBeat.withAlpha(0.6f) : theme::gridSub.withAlpha(0.5f));
            g.fillRect(xOf(b), 0.0f, 1.0f, static_cast<float>(getHeight()));
        }
        if (p.loop) {
            g.setColour(theme::accent.withAlpha(0.06f));
            g.fillRect(juce::Rectangle<float>(xOf(p.loopStart), 0, xOf(p.loopEnd) - xOf(p.loopStart), static_cast<float>(getHeight())));
        }
        for (int i = 0; i < n; ++i) {
            const auto& t = p.tracks[static_cast<size_t>(i)];
            g.setColour(theme::outline.withAlpha(0.7f));
            g.fillRect(kHeaderW, (i + 1) * kRowH - 1, getWidth() - kHeaderW, 1);
            if (t.generator) paintGenerator(g, i, t);
            for (size_t c = 0; c < t.clips.size(); ++c) paintClip(g, i, *t.clips[c], isSelected(i, static_cast<int>(c)));
        }
        paintRecording(g);
        if (n == 0 || dropHighlight) {
            g.setColour(theme::textDim);
            g.setFont(juce::FontOptions(14.0f));
            g.drawText(n == 0 ? "Add a track from the Track menu, or drop audio / MIDI files here" : "Drop to import",
                       lanes.withTop(n * kRowH).withHeight(60), juce::Justification::centred);
        }
        if (dragMode == Mode::Band) {
            g.setColour(theme::accent2.withAlpha(0.12f));
            g.fillRect(band);
            g.setColour(theme::accent2.withAlpha(0.8f));
            g.drawRect(band, 1.0f);
        }
        if (state.tool == ArrangeState::Tool::Razor && hoverBeat >= 0 && hoverRow >= 0 && hoverRow < n) {
            g.setColour(juce::Colours::white);
            const float x = xOf(hoverBeat);
            if (hoverAll) g.fillRect(x, 0.0f, 1.5f, static_cast<float>(n * kRowH));
            else g.fillRect(x, static_cast<float>(hoverRow * kRowH), 1.5f, static_cast<float>(kRowH));
        }
        if (snapLine >= 0) {
            g.setColour(theme::evil);
            g.fillRect(xOf(snapLine), 0.0f, 1.0f, static_cast<float>(getHeight()));
        }
        g.setColour(theme::accent2);
        g.fillRect(xOf(session.engine.positionBeats()), 0.0f, 1.5f, static_cast<float>(getHeight()));
        g.restoreState();
    }

    // The take being recorded: a red region growing with the playhead, with the live waveform.
    void paintRecording(juce::Graphics& g) {
        if (!session.isRecording() || session.engine.isCountingIn()) return;
        const int64_t start = session.engine.recordStartSample();
        if (start < 0) return;
        const double spb = session.engine.sampleRate() * 60.0 / session.project.bpm;
        const double b0 = static_cast<double>(start) / spb, b1 = session.engine.positionBeats();
        if (b1 <= b0) return;
        auto takes = session.engine.liveTakes();
        for (int i = 0; i < static_cast<int>(session.project.tracks.size()); ++i) {
            const auto& t = session.project.tracks[static_cast<size_t>(i)];
            if (!t.arm) continue;
            auto r = juce::Rectangle<float>(xOf(b0), static_cast<float>(i * kRowH + 3), xOf(b1) - xOf(b0), static_cast<float>(kRowH - 7));
            g.setColour(juce::Colour(0xffff2a2a).withAlpha(0.22f));
            g.fillRoundedRectangle(r, 3);
            auto head = r.removeFromTop(14);
            g.setColour(juce::Colour(0xffff2a2a).withAlpha(0.85f));
            g.fillRoundedRectangle(head, 3);
            g.setColour(juce::Colours::white);
            g.setFont(juce::FontOptions(10.5f, juce::Font::bold));
            g.drawText("Recording...", head.reduced(4, 0), juce::Justification::centredLeft, true);
            if (t.type != TrackType::Audio || !takes) continue;
            for (const auto& take : *takes) {
                if (take->trackId != t.id) continue;
                const int np = take->numPeaks.load();
                const double peaksPerBeat = spb / DawEngine::AudioTake::kPeakBlock;
                const float mid = r.getCentreY(), amp = r.getHeight() * 0.48f;
                g.setColour(juce::Colours::white.withAlpha(0.85f));
                const int xa = std::max(kHeaderW, static_cast<int>(r.getX())), xb = std::min(getWidth(), static_cast<int>(r.getRight()));
                for (int x = xa; x < xb; ++x) {
                    const int p0 = static_cast<int>((beatAt(static_cast<float>(x)) - b0) * peaksPerBeat);
                    const int p1 = std::max(p0 + 1, static_cast<int>((beatAt(static_cast<float>(x + 1)) - b0) * peaksPerBeat));
                    float pk = 0;
                    for (int k = std::max(0, p0); k < std::min(np, p1); ++k) pk = std::max(pk, take->peaks[static_cast<size_t>(k)]);
                    const float h = std::min(1.0f, pk) * amp;
                    g.fillRect(static_cast<float>(x), mid - h, 1.0f, std::max(1.0f, h * 2));
                }
            }
        }
    }

    void paintGenerator(juce::Graphics& g, int row, const Track& t) {
        const auto& song = t.generator->state.song;
        const float alpha = t.generatorOn && !t.mute ? 1.0f : 0.4f;
        const float top = static_cast<float>(row * kRowH + 3), h = static_cast<float>(kRowH - 7);
        static const mdm::TrackGroup order[] = {mdm::TrackGroup::Cymbals, mdm::TrackGroup::HiHat, mdm::TrackGroup::Toms, mdm::TrackGroup::Snare, mdm::TrackGroup::Kick};
        for (size_t i = 0; i < song.sections.size(); ++i) {
            const double s0 = static_cast<double>(song.sectionStart(i)) / mdm::kPPQ;
            const double s1 = s0 + static_cast<double>(song.sectionLength(i)) / mdm::kPPQ;
            auto r = juce::Rectangle<float>(xOf(s0), top, xOf(s1) - xOf(s0), h).reduced(0.5f, 0);
            if (r.getRight() < kHeaderW || r.getX() > getWidth()) continue;
            const auto& sec = song.sections[i];
            const auto col = theme::forSection(static_cast<int>(sec.type));
            g.setColour(col.withAlpha(0.22f * alpha));
            g.fillRoundedRectangle(r, 3);
            auto head = r.removeFromTop(14);
            g.setColour(col.withAlpha(0.9f * alpha));
            g.fillRoundedRectangle(head, 3);
            g.setColour(juce::Colours::white.withAlpha(alpha));
            g.setFont(juce::FontOptions(10.5f, juce::Font::bold));
            g.drawText(sec.name.empty() ? juce::String(mdm::sectionTypeName(sec.type)) : juce::String(sec.name), head.reduced(4, 0), juce::Justification::centredLeft, true);
            const float laneH = (r.getHeight() - 4) / 5.0f;
            for (const auto& hit : sec.hits) {
                const auto grp = mdm::groupOf(hit.art);
                int lane = 0;
                while (lane < 5 && order[lane] != grp) ++lane;
                if (lane >= 5) continue;
                const float x = xOf(s0 + static_cast<double>(hit.tick) / mdm::kPPQ);
                if (x < kHeaderW || x > getWidth()) continue;
                g.setColour(theme::forGroup(grp).withAlpha(alpha * (0.45f + 0.55f * hit.velocity / 127.0f)));
                g.fillRect(x, r.getY() + 2 + lane * laneH, state.pxPerBeat >= 16 ? 2.0f : 1.0f, std::max(1.0f, laneH - 1));
            }
            g.setColour(col.withAlpha(0.8f * alpha));
            g.drawRoundedRectangle(juce::Rectangle<float>(xOf(s0), top, xOf(s1) - xOf(s0), h).reduced(0.5f, 0), 3, 1);
        }
    }

    void paintClip(juce::Graphics& g, int row, const Clip& c, bool selected) {
        auto full = clipRect(row, c);
        auto r = full;
        if (r.getRight() < kHeaderW || r.getX() > getWidth()) return;
        const auto col = c.muted ? theme::textDim.darker(0.4f) : (c.colour.isTransparent() ? theme::accent : c.colour);
        g.setColour(col.withAlpha(c.muted ? 0.15f : 0.28f));
        g.fillRoundedRectangle(r, 3);
        auto head = r.removeFromTop(14);
        g.setColour(col.withAlpha(0.85f));
        g.fillRoundedRectangle(head, 3);
        g.setColour(juce::Colours::white.withAlpha(c.muted ? 0.6f : 1.0f));
        g.setFont(juce::FontOptions(10.5f, juce::Font::bold));
        juce::String label = (c.muted ? "[M] " : "") + c.name;
        if (std::abs(c.gainDb) > 0.05f) label << "  " << (c.gainDb > 0 ? "+" : "") << juce::String(c.gainDb, 1) << " dB";
        g.drawText(label, head.reduced(4, 0), juce::Justification::centredLeft, true);
        g.setColour(col.brighter(0.4f).withAlpha(c.muted ? 0.4f : 1.0f));
        if (c.kind == Clip::Kind::Midi) {
            int lo = 127, hi = 0;
            for (const auto& n : c.notes) { lo = std::min(lo, n.note); hi = std::max(hi, n.note); }
            const float span = static_cast<float>(std::max(12, hi - lo + 1));
            for (const auto& n : c.notes) {
                if (n.start >= c.length) continue;
                const float x0 = xOf(c.start + n.start), x1 = xOf(c.start + std::min(n.start + n.length, c.length));
                const float y = r.getBottom() - 2 - (static_cast<float>(n.note - lo) + 1) / span * (r.getHeight() - 4);
                g.fillRect(x0, y, std::max(1.5f, x1 - x0), std::max(1.5f, (r.getHeight() - 4) / span));
            }
        } else if (c.audio) {
            const auto& a = c.audio->audio;
            const double rate = c.audio->sampleRate;
            const float mid = r.getCentreY(), amp = r.getHeight() * 0.48f * std::min(2.0f, dbToGain(c.gainDb));
            const int x0 = std::max(kHeaderW, static_cast<int>(r.getX())), x1 = std::min(getWidth(), static_cast<int>(r.getRight()));
            const double secPerPx = 60.0 / session.project.bpm / state.pxPerBeat;
            const int perPx = std::max(1, static_cast<int>(secPerPx * rate));
            const int stride = std::max(1, perPx / 48);
            for (int x = x0; x < x1; ++x) {
                const double t = c.offsetSec + (beatAt(static_cast<float>(x)) - c.start) * 60.0 / session.project.bpm;
                const int s0 = static_cast<int>(t * rate);
                if (s0 < 0 || s0 >= a.getNumSamples()) continue;
                float peak = 0;
                for (int k = s0; k < std::min(a.getNumSamples(), s0 + perPx); k += stride)
                    for (int ch = 0; ch < a.getNumChannels(); ++ch) peak = std::max(peak, std::abs(a.getSample(ch, k)));
                const float h = std::min(r.getHeight() * 0.5f, std::min(1.0f, peak) * amp);
                g.fillRect(static_cast<float>(x), mid - h, 1.0f, std::max(1.0f, h * 2));
            }
            // Fades.
            const double bps = session.project.bpm / 60.0;
            g.setColour(juce::Colours::white.withAlpha(0.8f));
            if (c.fadeInSec > 0) g.drawLine(full.getX(), full.getBottom(), xOf(c.start + c.fadeInSec * bps), full.getY() + 14, 1.5f);
            if (c.fadeOutSec > 0) g.drawLine(xOf(c.end() - c.fadeOutSec * bps), full.getY() + 14, full.getRight(), full.getBottom(), 1.5f);
            // Fade handles.
            if (selected) {
                g.fillRect(xOf(c.start + c.fadeInSec * bps) - 3, full.getY() + 12, 6.0f, 6.0f);
                g.fillRect(xOf(c.end() - c.fadeOutSec * bps) - 3, full.getY() + 12, 6.0f, 6.0f);
            }
        } else {
            g.setColour(theme::accent);
            g.drawText("Missing file", r, juce::Justification::centred);
        }
        g.setColour(selected ? juce::Colours::white : col.withAlpha(0.9f));
        g.drawRoundedRectangle(full, 3, selected ? 2.0f : 1.0f);
    }

    // ------------------------------------------------------------------ mouse
    enum class Mode { None, Move, Resize, TrimStart, FadeIn, FadeOut, Band, Draw };
    bool hitClip(juce::Point<int> p, int& ti, int& ci, Mode& hitMode) const {
        ti = rowAt(p.y);
        const auto* t = ti >= 0 && ti < static_cast<int>(session.project.tracks.size()) ? &session.project.tracks[static_cast<size_t>(ti)] : nullptr;
        if (!t || p.x < kHeaderW) return false;
        for (int i = static_cast<int>(t->clips.size()) - 1; i >= 0; --i) {
            const auto& c = *t->clips[static_cast<size_t>(i)];
            const auto r = clipRect(ti, c);
            if (!r.contains(p.toFloat())) continue;
            ci = i;
            const bool audio = c.kind == Clip::Kind::Audio;
            const double bps = session.project.bpm / 60.0;
            if (audio && p.y < r.getY() + 20 && std::abs(p.x - xOf(c.start + c.fadeInSec * bps)) < 6 && isSelected(ti, i)) hitMode = Mode::FadeIn;
            else if (audio && p.y < r.getY() + 20 && std::abs(p.x - xOf(c.end() - c.fadeOutSec * bps)) < 6 && isSelected(ti, i)) hitMode = Mode::FadeOut;
            else if (p.x > r.getRight() - 7) hitMode = Mode::Resize;
            else if (p.x < r.getX() + 7 && audio) hitMode = Mode::TrimStart;
            else hitMode = Mode::Move;
            return true;
        }
        return false;
    }
    void mouseMove(const juce::MouseEvent& e) override {
        hoverBeat = -1;
        if (state.tool == ArrangeState::Tool::Razor) {
            hoverRow = rowAt(e.y);
            hoverAll = e.mods.isShiftDown();
            hoverBeat = std::max(0.0, snapBeat(beatAt(static_cast<float>(e.x)), snapValue(e.mods.isAltDown())));
            setMouseCursor(juce::MouseCursor::IBeamCursor);
            repaint();
            return;
        }
        int ti, ci;
        Mode m;
        using T = ArrangeState::Tool;
        if (state.tool == T::Eraser || state.tool == T::Mute || state.tool == T::Glue) { setMouseCursor(juce::MouseCursor::PointingHandCursor); return; }
        if (state.tool == T::Pencil) { setMouseCursor(juce::MouseCursor::CrosshairCursor); return; }
        if (hitClip(e.getPosition(), ti, ci, m))
            setMouseCursor(m == Mode::Move ? juce::MouseCursor::DraggingHandCursor : (m == Mode::FadeIn || m == Mode::FadeOut) ? juce::MouseCursor::CrosshairCursor : juce::MouseCursor::LeftRightResizeCursor);
        else setMouseCursor(juce::MouseCursor::NormalCursor);
    }
    void mouseExit(const juce::MouseEvent&) override { hoverBeat = -1; repaint(); }

    void select(int ti, int ci, bool add) {
        if (!add) state.selection.clear();
        if (ci >= 0) {
            const auto p = std::make_pair(ti, ci);
            auto it = std::find(state.selection.begin(), state.selection.end(), p);
            if (add && it != state.selection.end()) state.selection.erase(it);
            else if (it == state.selection.end()) state.selection.push_back(p);
        }
        state.selTrack = ti;
        state.selClip = ci;
    }

    void mouseDown(const juce::MouseEvent& e) override {
        grabKeyboardFocus();
        dragMode = Mode::None;
        external = false;
        checkpointed = false;
        snapLine = -1;
        int ti = rowAt(e.y), ci = -1;
        Mode m = Mode::None;
        const bool hit = hitClip(e.getPosition(), ti, ci, m);
        const bool validTrack = ti >= 0 && ti < static_cast<int>(session.project.tracks.size());
        if (validTrack) state.selTrack = ti;
        const double beat = std::max(0.0, beatAt(static_cast<float>(e.x)));
        using T = ArrangeState::Tool;
        if (e.mods.isPopupMenu()) {
            if (hit) { if (!isSelected(ti, ci)) select(ti, ci, false); clipMenu(ti, ci); }
            else if (validTrack && session.track(ti)->type != TrackType::Audio) laneMenu(ti, beat);
            if (state.repaintAll) state.repaintAll();
            return;
        }
        switch (state.tool) {
            case T::Razor:
                if (e.mods.isShiftDown()) {
                    const int n = session.splitAll(snapBeat(beat, snapValue(e.mods.isAltDown())), false);
                    juce::ignoreUnused(n);
                } else if (hit) {
                    session.splitClip(ti, ci, snapBeat(beat, snapValue(e.mods.isAltDown())));
                }
                state.selection.clear();
                state.selClip = -1;
                break;
            case T::Eraser:
                if (hit) { session.deleteClip(ti, ci); state.selection.clear(); state.selClip = -1; }
                break;
            case T::Mute:
                if (hit) {
                    session.checkpoint("Mute clip");
                    Clip c = *session.clipAt(ti, ci);
                    c.muted = !c.muted;
                    session.replaceClip(ti, ci, c);
                }
                break;
            case T::Glue:
                if (hit) glueAt(ti, ci);
                break;
            case T::Pencil:
                if (hit) {
                    select(ti, ci, false);
                    if (session.clipAt(ti, ci)->kind == Clip::Kind::Midi && state.openClip) state.openClip(ti, ci);
                } else if (validTrack && session.track(ti)->type != TrackType::Audio) {
                    const double bar = session.project.beatsPerBar();
                    const double sn = snapValue(false) > 0 ? snapValue(false) : bar;
                    drawStart = std::max(0.0, std::floor(beat / sn) * sn);
                    const int c = session.addMidiClip(ti, drawStart, std::max(sn, 1.0));
                    select(ti, c, false);
                    dragTrack = ti;
                    dragClip = c;
                    dragMode = Mode::Draw;
                }
                break;
            case T::Select:
            default:
                if (hit) {
                    const bool add = e.mods.isShiftDown() || e.mods.isCommandDown();
                    if (add) select(ti, ci, true);
                    else if (!isSelected(ti, ci)) select(ti, ci, false);
                    else { state.selTrack = ti; state.selClip = ci; }
                    dragMode = m;
                    dragTrack = ti;
                    dragClip = ci;
                    originals.clear();
                    for (const auto& [st, sc] : state.selection)
                        if (auto* c = session.clipAt(st, sc)) originals.push_back({st, sc, *c});
                    if (originals.empty()) originals.push_back({ti, ci, *session.clipAt(ti, ci)});
                    original = *session.clipAt(ti, ci);
                } else {
                    if (!(e.mods.isShiftDown() || e.mods.isCommandDown())) { state.selection.clear(); state.selClip = -1; }
                    if (e.x >= kHeaderW) { dragMode = Mode::Band; band = {}; anchor = e.position; }
                }
                break;
        }
        if (state.repaintAll) state.repaintAll();
    }

    // Snaps `beat` to the grid, or to the edge of another clip / the playhead / loop points when
    // "snap to clips" is on and one is within 8 pixels.
    double snapMove(double beat, bool bypass, int exceptTrack, int exceptClip, double length) {
        snapLine = -1;
        if (bypass) return beat;
        if (state.snapToClips) {
            double best = 8.0 / state.pxPerBeat, target = 0;
            bool found = false;
            auto consider = [&](double edge, double offset) {
                const double d = std::abs(beat + offset - edge);
                if (d < best) { best = d; target = edge - offset; found = true; snapLine = edge; }
            };
            const auto& p = session.project;
            for (int t = 0; t < static_cast<int>(p.tracks.size()); ++t)
                for (int c = 0; c < static_cast<int>(p.tracks[static_cast<size_t>(t)].clips.size()); ++c) {
                    if (t == exceptTrack && c == exceptClip) continue;
                    if (std::find(state.selection.begin(), state.selection.end(), std::make_pair(t, c)) != state.selection.end()) continue;
                    const auto& cl = *p.tracks[static_cast<size_t>(t)].clips[static_cast<size_t>(c)];
                    consider(cl.start, 0);
                    consider(cl.end(), 0);
                    consider(cl.start, length);
                    consider(cl.end(), length);
                }
            consider(session.engine.positionBeats(), 0);
            if (p.loop) { consider(p.loopStart, 0); consider(p.loopEnd, 0); consider(p.loopEnd, length); }
            if (found) return target;
        }
        return snapBeat(beat, snapValue(false));
    }

    void mouseDrag(const juce::MouseEvent& e) override {
        if (dragMode == Mode::None) return;
        if (dragMode == Mode::Band) {
            band = juce::Rectangle<float>(anchor, e.position);
            state.selection.clear();
            const auto& p = session.project;
            for (int t = 0; t < static_cast<int>(p.tracks.size()); ++t)
                for (int c = 0; c < static_cast<int>(p.tracks[static_cast<size_t>(t)].clips.size()); ++c)
                    if (band.intersects(clipRect(t, *p.tracks[static_cast<size_t>(t)].clips[static_cast<size_t>(c)]))) state.selection.push_back({t, c});
            if (!state.selection.empty()) { state.selTrack = state.selection.front().first; state.selClip = state.selection.front().second; }
            repaint();
            return;
        }
        if (dragMode == Mode::Draw) {
            auto* c = session.clipAt(dragTrack, dragClip);
            if (!c) return;
            const double sn = snapValue(false) > 0 ? snapValue(false) : 1.0;
            Clip cc = *c;
            cc.length = std::max(sn, std::ceil((std::max(0.0, beatAt(static_cast<float>(e.x))) - drawStart) / sn - 1e-9) * sn);
            session.replaceClip(dragTrack, dragClip, cc);
            return;
        }
        if (e.getDistanceFromDragStart() < 3) return;
        auto* t = session.track(dragTrack);
        if (!t || dragClip >= static_cast<int>(t->clips.size())) return;
        // Dragging a clip out of the window exports it (MIDI as .mid, audio as its file).
        if (dragMode == Mode::Move && !external && !getParentComponent()->getLocalBounds().contains(getParentComponent()->getLocalPoint(this, e.getPosition()))) {
            external = true;
            const auto f = original.kind == Clip::Kind::Midi ? session.writeClipMidi(original) : original.file;
            if (f.existsAsFile()) juce::DragAndDropContainer::performExternalDragDropOfFiles({f.getFullPathName()}, false, this);
            return;
        }
        if (external) return;
        if (!checkpointed) {
            session.checkpoint(dragMode == Mode::Move ? "Move clips" : dragMode == Mode::FadeIn || dragMode == Mode::FadeOut ? "Fade" : "Resize clip");
            checkpointed = true;
        }
        const double d = e.getDistanceFromDragStartX() / state.pxPerBeat;
        const bool free = e.mods.isAltDown();
        const double bpm = session.project.bpm;
        Clip c = original;
        if (dragMode == Mode::Move) {
            const double ns = std::max(0.0, snapMove(original.start + d, free, dragTrack, dragClip, original.length));
            const double delta = ns - original.start;
            const int target = rowAt(e.y);
            auto* tt = session.track(target);
            if (originals.size() == 1 && tt && target != dragTrack && compatible(tt->type, t->type)) {
                // Single clip: may move to another track of the same kind.
                c.start = ns;
                t->clips.erase(t->clips.begin() + dragClip);
                tt->clips.push_back(std::make_shared<Clip>(c));
                dragTrack = target;
                dragClip = static_cast<int>(tt->clips.size()) - 1;
                originals = {{dragTrack, dragClip, original}};
                state.selection = {{dragTrack, dragClip}};
                state.selTrack = target;
                state.selClip = dragClip;
                session.changed();
                return;
            }
            double minStart = 0;
            for (const auto& o : originals) minStart = std::min(minStart, o.clip.start + delta);
            for (const auto& o : originals) {
                Clip m = o.clip;
                m.start = o.clip.start + delta - minStart;
                if (auto* t2 = session.track(o.track); t2 && o.index < static_cast<int>(t2->clips.size())) t2->clips[static_cast<size_t>(o.index)] = std::make_shared<Clip>(m);
            }
            session.changed();
            return;
        }
        if (dragMode == Mode::Resize) {
            if (c.kind == Clip::Kind::Midi) {
                const double sn = free ? 0.0 : std::max(snapValue(false), 0.0);
                const double end = std::max(original.start + std::max(sn, 0.25), snapMove(original.end() + d, free, dragTrack, dragClip, 0));
                c.length = end - c.start;
            } else if (c.audio) {
                const double avail = c.audio->audio.getNumSamples() / c.audio->sampleRate - c.offsetSec;
                const double end = snapMove(original.end() + d, free, dragTrack, dragClip, 0);
                c.lengthSec = juce::jlimit(0.05, avail, (end - original.start) * 60.0 / bpm);
                c.length = c.lengthSec * bpm / 60.0;
            }
        } else if (dragMode == Mode::TrimStart && c.audio) {
            const double ns = std::max(0.0, snapMove(original.start + d, free, dragTrack, dragClip, 0));
            double delta = (ns - original.start) * 60.0 / bpm;
            delta = juce::jlimit(-original.offsetSec, original.lengthSec - 0.05, delta);
            c.start = original.start + delta * bpm / 60.0;
            c.offsetSec = original.offsetSec + delta;
            c.lengthSec = original.lengthSec - delta;
            c.length = c.lengthSec * bpm / 60.0;
        } else if (dragMode == Mode::FadeIn) {
            c.fadeInSec = juce::jlimit(0.0, original.lengthSec - original.fadeOutSec, original.fadeInSec + d * 60.0 / bpm);
        } else if (dragMode == Mode::FadeOut) {
            c.fadeOutSec = juce::jlimit(0.0, original.lengthSec - original.fadeInSec, original.fadeOutSec - d * 60.0 / bpm);
        }
        session.replaceClip(dragTrack, dragClip, c);
    }
    void mouseUp(const juce::MouseEvent&) override {
        dragMode = Mode::None;
        snapLine = -1;
        repaint();
    }
    void mouseDoubleClick(const juce::MouseEvent& e) override {
        if (state.tool != ArrangeState::Tool::Select) return;
        int ti, ci = -1;
        Mode m;
        if (hitClip(e.getPosition(), ti, ci, m)) {
            if (session.clipAt(ti, ci)->kind == Clip::Kind::Midi && state.openClip) state.openClip(ti, ci);
            return;
        }
        ti = rowAt(e.y);
        auto* t = session.track(ti);
        if (!t || e.x < kHeaderW) return;
        if (t->generator && !t->generator->state.song.sections.empty() &&
            beatAt(static_cast<float>(e.x)) < static_cast<double>(t->generator->state.song.totalLength()) / mdm::kPPQ) {
            if (state.openGenerator) state.openGenerator(ti);
            return;
        }
        if (t->type != TrackType::Audio) {
            const double beat = std::floor(beatAt(static_cast<float>(e.x)) / session.project.beatsPerBar()) * session.project.beatsPerBar();
            const int c = session.addMidiClip(ti, std::max(0.0, beat), session.project.beatsPerBar());
            if (state.openClip) state.openClip(ti, c);
        }
    }
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override {
        int ti, ci;
        Mode m;
        if (e.mods.isAltDown() && hitClip(e.getPosition(), ti, ci, m)) {  // clip gain
            Clip c = *session.clipAt(ti, ci);
            c.gainDb = juce::jlimit(-48.0f, 24.0f, c.gainDb + (w.deltaY > 0 ? 1.0f : -1.0f));
            session.replaceClip(ti, ci, c);
            return;
        }
        if (e.mods.isCommandDown() || e.mods.isCtrlDown()) {
            const double anchorBeat = beatAt(static_cast<float>(e.x));
            state.pxPerBeat = juce::jlimit(2.0, 400.0, state.pxPerBeat * (w.deltaY > 0 ? 1.15 : 1 / 1.15));
            state.scroll = std::max(0.0, anchorBeat - (e.x - kHeaderW) / state.pxPerBeat);
            if (state.repaintAll) state.repaintAll();
        } else if (e.mods.isShiftDown() || std::abs(w.deltaX) > std::abs(w.deltaY)) {
            const float dd = std::abs(w.deltaX) > 0 ? w.deltaX : w.deltaY;
            state.scroll = std::max(0.0, state.scroll - dd * 400.0 / state.pxPerBeat);
            if (state.repaintAll) state.repaintAll();
        } else {
            Component::mouseWheelMove(e, w);
        }
    }
    bool keyPressed(const juce::KeyPress& k) override { return state.handleKey ? state.handleKey(k) : false; }

    void glueAt(int ti, int ci) {
        std::vector<int> idx;
        for (const auto& [t, c] : state.selection) if (t == ti) idx.push_back(c);
        if (idx.size() < 2) {
            // Glue the clicked clip with the next clip on the track.
            const auto& clips = session.project.tracks[static_cast<size_t>(ti)].clips;
            const auto& cur = *clips[static_cast<size_t>(ci)];
            int next = -1;
            double best = 1e18;
            for (int i = 0; i < static_cast<int>(clips.size()); ++i)
                if (i != ci && clips[static_cast<size_t>(i)]->start >= cur.start && clips[static_cast<size_t>(i)]->start - cur.start < best) { best = clips[static_cast<size_t>(i)]->start - cur.start; next = i; }
            idx = {ci};
            if (next >= 0) idx.push_back(next);
        }
        juce::String err;
        if (!session.glueClips(ti, idx, err) && session.onMessage) session.onMessage(err);
        state.selection.clear();
        state.selClip = -1;
    }
    void clipMenu(int ti, int ci) {
        const auto c = *session.clipAt(ti, ci);
        juce::PopupMenu m;
        if (c.kind == Clip::Kind::Midi) m.addItem(1, "Edit notes");
        m.addItem(10, "Split at playhead (S)");
        m.addItem(2, "Duplicate (Ctrl/Cmd+D)");
        m.addItem(11, c.muted ? "Unmute (M)" : "Mute (M)");
        m.addItem(12, "Glue with next (G)");
        if (c.kind == Clip::Kind::Audio) {
            juce::PopupMenu gain;
            gain.addItem(20, "+3 dB");
            gain.addItem(21, "-3 dB");
            gain.addItem(22, "Normalize to -1 dBFS");
            gain.addItem(23, "Reset gain");
            m.addSubMenu("Clip gain (Alt + wheel)", gain);
            m.addItem(24, "Remove fades");
        }
        m.addSeparator();
        m.addItem(3, "Delete");
        if (c.kind == Clip::Kind::Midi) m.addItem(4, "Export as MIDI file...");
        else m.addItem(5, "Show audio file");
        m.showMenuAsync({}, [this, ti, ci, c](int r) {
            auto apply = [&](std::function<void(Clip&)> fn, const char* what) {
                session.checkpoint(what);
                Clip x = c;
                fn(x);
                session.replaceClip(ti, ci, x);
            };
            if (r == 1 && state.openClip) state.openClip(ti, ci);
            if (r == 2 && state.duplicate) state.duplicate();
            if (r == 3) { session.deleteClip(ti, ci); state.selection.clear(); state.selClip = -1; }
            if (r == 10) session.splitClip(ti, ci, session.engine.positionBeats());
            if (r == 11) apply([](Clip& x) { x.muted = !x.muted; }, "Mute clip");
            if (r == 12) glueAt(ti, ci);
            if (r == 20) apply([](Clip& x) { x.gainDb = std::min(24.0f, x.gainDb + 3); }, "Clip gain");
            if (r == 21) apply([](Clip& x) { x.gainDb = std::max(-48.0f, x.gainDb - 3); }, "Clip gain");
            if (r == 23) apply([](Clip& x) { x.gainDb = 0; }, "Clip gain");
            if (r == 24) apply([](Clip& x) { x.fadeInSec = x.fadeOutSec = 0; }, "Remove fades");
            if (r == 22 && c.audio) {
                float peak = 0;
                const auto& a = c.audio->audio;
                const int s0 = static_cast<int>(c.offsetSec * c.audio->sampleRate);
                const int n = std::min(a.getNumSamples() - s0, static_cast<int>(c.lengthSec * c.audio->sampleRate));
                for (int ch = 0; ch < a.getNumChannels() && n > 0; ++ch) peak = std::max(peak, a.getMagnitude(ch, s0, n));
                if (peak > 1e-6f) apply([peak](Clip& x) { x.gainDb = juce::jlimit(-48.0f, 24.0f, -1.0f - 20.0f * std::log10(peak)); }, "Normalize");
            }
            if (r == 4) {
                chooser = std::make_unique<juce::FileChooser>("Export MIDI clip", juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile(c.name + ".mid"), "*.mid");
                chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [this, c](const juce::FileChooser& fc) {
                    if (fc.getResult() != juce::File()) session.writeClipMidi(c).copyFileTo(fc.getResult());
                });
            }
            if (r == 5) c.file.revealToUser();
        });
    }
    void laneMenu(int ti, double beat) {
        juce::PopupMenu m2;
        m2.addItem(1, "New MIDI clip here");
        m2.addItem(2, "Paste here", !state.clipboard.empty());
        const double b = snapBeat(beat, std::max(1.0, state.snap));
        m2.showMenuAsync({}, [this, ti, b](int r) {
            if (r == 1) { const int c = session.addMidiClip(ti, b, session.project.beatsPerBar()); if (state.openClip) state.openClip(ti, c); }
            if (r == 2 && state.paste) { state.selTrack = ti; session.engine.locate(b); state.paste(b); }
        });
    }

    // ------------------------------------------------------------------ file drop
    bool isInterestedInFileDrag(const juce::StringArray& files) override {
        for (const auto& f : files)
            if (juce::File(f).hasFileExtension("wav;aif;aiff;flac;mp3;ogg;mid;midi")) return true;
        return false;
    }
    void fileDragEnter(const juce::StringArray&, int, int) override { dropHighlight = true; repaint(); }
    void fileDragExit(const juce::StringArray&) override { dropHighlight = false; repaint(); }
    void filesDropped(const juce::StringArray& files, int x, int y) override {
        dropHighlight = false;
        double beat = std::max(0.0, snapBeat(beatAt(static_cast<float>(x)), std::max(snapValue(false), 1.0)));
        if (x < kHeaderW) beat = 0;
        juce::StringArray errors;
        int ti = rowAt(y);
        for (const auto& path : files) {
            const juce::File f(path);
            const bool midi = f.hasFileExtension("mid;midi");
            auto* t = session.track(ti);
            int target = ti;
            if (!t || (midi ? t->type == TrackType::Audio : t->type != TrackType::Audio))
                target = session.addTrack(midi ? TrackType::Midi : TrackType::Audio, f.getFileNameWithoutExtension());
            juce::String err;
            if (!(midi ? session.importMidi(target, f, beat, err) : session.importAudio(target, f, beat, err))) errors.add(err);
            ti = target + 1;
        }
        if (!errors.isEmpty()) juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Import", errors.joinIntoString("\n"));
        repaint();
    }

    std::vector<std::unique_ptr<Header>> headers;

private:
    struct Orig { int track, index; Clip clip; };
    Session& session;
    ArrangeState& state;
    Mode dragMode = Mode::None;
    Clip original;
    std::vector<Orig> originals;
    int dragTrack = -1, dragClip = -1;
    bool external = false, checkpointed = false, dropHighlight = false;
    juce::Rectangle<float> band;
    juce::Point<float> anchor;
    double drawStart = 0, hoverBeat = -1, snapLine = -1;
    int hoverRow = -1;
    bool hoverAll = false;
    std::unique_ptr<juce::FileChooser> chooser;
};

// -------------------------------------------------------------------------------- ArrangeView

ArrangeView::ArrangeView(Session& s, ArrangeState& st) : session(s), state(st) {
    ruler = std::make_unique<Ruler>(s, st);
    content = std::make_unique<Content>(s, st);
    addAndMakeVisible(*ruler);
    viewport.setViewedComponent(content.get(), false);
    viewport.setScrollBarsShown(true, false);
    viewport.setScrollBarThickness(10);
    addAndMakeVisible(viewport);
    hbar.addListener(this);
    hbar.setAutoHide(false);
    addAndMakeVisible(hbar);
    zoomSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    zoomSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    zoomSlider.setRange(2, 300, 0.1);
    zoomSlider.setSkewFactorFromMidPoint(30);
    zoomSlider.setValue(state.pxPerBeat, juce::dontSendNotification);
    zoomSlider.setTooltip("Zoom (or Ctrl/Cmd + mouse wheel)");
    zoomSlider.onValueChange = [this] { state.pxPerBeat = zoomSlider.getValue(); refresh(); };
    zoomLabel.setColour(juce::Label::textColourId, theme::textDim);
    addAndMakeVisible(zoomLabel);
    addAndMakeVisible(zoomSlider);
    snapBox.addItemList({"1/32", "1/16", "1/8", "1/4", "1/2", "Bar", "1/8T", "1/16T"}, 1);
    snapBox.setSelectedId(4, juce::dontSendNotification);
    snapBox.setTooltip("Grid for snapping clips, the razor, the pencil and the playhead");
    snapBox.onChange = [this] {
        static const double v[] = {0.125, 0.25, 0.5, 1, 2, -1, 1.0 / 3, 1.0 / 6};
        const double x = v[snapBox.getSelectedItemIndex()];
        state.snap = x < 0 ? session.project.beatsPerBar() : x;
        content->repaint();
    };
    addAndMakeVisible(snapBox);
    snapBtn.setClickingTogglesState(true);
    snapBtn.setTooltip("Snap to the grid on every track (hold Alt while dragging to move freely)");
    snapBtn.onClick = [this] { state.snapOn = snapBtn.getToggleState(); content->repaint(); };
    magnetBtn.setClickingTogglesState(true);
    magnetBtn.setTooltip("Also snap to the edges of clips on all tracks, the playhead and the loop");
    magnetBtn.onClick = [this] { state.snapToClips = magnetBtn.getToggleState(); };
    splitBtn.setTooltip("Split the selected clips at the playhead (S). Shift+S splits every track");
    splitBtn.onClick = [this] { if (state.handleKey) state.handleKey(juce::KeyPress('s')); };
    inspectorBtn.setClickingTogglesState(true);
    inspectorBtn.setTooltip("Show the selected track's channel strip (instrument and plug-in inserts) beside the tracks");
    inspectorBtn.onClick = [this] { state.inspectorOn = inspectorBtn.getToggleState(); if (state.setInspector) state.setInspector(state.inspectorOn); };
    for (auto* b : {&snapBtn, &magnetBtn, &splitBtn, &inspectorBtn}) addAndMakeVisible(*b);
    const char* names[] = {"Select", "Razor", "Pencil", "Eraser", "Mute", "Glue"};
    const char* tips[] = {"Select tool (1): click, Shift-click and drag a box to select; drag to move; drag edges to resize/trim; drag the corner handles of audio clips for fades",
                          "Razor tool (2): click a clip to split it; Shift-click splits all tracks",
                          "Pencil tool (3): drag on a MIDI or drum track to draw a clip; click a MIDI clip to edit its notes",
                          "Eraser tool (4): click clips to delete them",
                          "Mute tool (5): click clips to mute or unmute them",
                          "Glue tool (6): click a clip to join it with the next one (or all selected clips on that track)"};
    for (int i = 0; i < 6; ++i) {
        toolBtns[i].setButtonText(names[i]);
        toolBtns[i].setTooltip(tips[i]);
        toolBtns[i].setRadioGroupId(91);
        toolBtns[i].setClickingTogglesState(true);
        toolBtns[i].onClick = [this, i] { state.tool = static_cast<ArrangeState::Tool>(i); if (state.toolChanged) state.toolChanged(); };
        addAndMakeVisible(toolBtns[i]);
    }
    updateTools();
    session.addChangeListener(this);
    refresh();
    startTimerHz(30);
}

ArrangeView::~ArrangeView() { session.removeChangeListener(this); }

void ArrangeView::updateTools() {
    for (int i = 0; i < 6; ++i) toolBtns[i].setToggleState(static_cast<int>(state.tool) == i, juce::dontSendNotification);
    snapBtn.setToggleState(state.snapOn, juce::dontSendNotification);
    magnetBtn.setToggleState(state.snapToClips, juce::dontSendNotification);
    inspectorBtn.setToggleState(state.inspectorOn, juce::dontSendNotification);
}

void ArrangeView::refresh() {
    content->rebuild();
    resized();
    ruler->repaint();
    zoomSlider.setValue(state.pxPerBeat, juce::dontSendNotification);
}

void ArrangeView::zoom(double f) {
    state.pxPerBeat = juce::jlimit(2.0, 400.0, state.pxPerBeat * f);
    refresh();
}

void ArrangeView::paint(juce::Graphics& g) {
    g.setColour(theme::panel.withAlpha(0.95f));
    g.fillRect(0, 0, getWidth(), kToolH);
    g.setColour(theme::outline);
    g.fillRect(0, kToolH - 1, getWidth(), 1);
    g.setColour(theme::panel.withAlpha(0.95f));
    g.fillRect(0, kToolH, kHeaderW, kRulerH);
    g.setColour(theme::textDim);
    g.setFont(juce::FontOptions(10.0f));
    g.drawText("TRACKS", 10, kToolH, kHeaderW - 20, kRulerH, juce::Justification::centredLeft);
    g.fillRect(0, getHeight() - 14, getWidth(), 14);
}

void ArrangeView::resized() {
    auto r = getLocalBounds();
    auto bar = r.removeFromTop(kToolH).reduced(6, 5);
    for (int i = 0; i < 6; ++i) { toolBtns[i].setBounds(bar.removeFromLeft(62)); bar.removeFromLeft(i == 5 ? 14 : 2); }
    snapBtn.setBounds(bar.removeFromLeft(52));
    bar.removeFromLeft(4);
    snapBox.setBounds(bar.removeFromLeft(72));
    bar.removeFromLeft(4);
    magnetBtn.setBounds(bar.removeFromLeft(100));
    bar.removeFromLeft(14);
    splitBtn.setBounds(bar.removeFromLeft(52));
    inspectorBtn.setBounds(bar.removeFromRight(84));
    bar.removeFromRight(14);
    zoomSlider.setBounds(bar.removeFromRight(160));
    zoomLabel.setBounds(bar.removeFromRight(42));
    auto top = r.removeFromTop(kRulerH);
    top.removeFromLeft(kHeaderW);
    ruler->setBounds(top);
    auto bottom = r.removeFromBottom(14);
    hbar.setBounds(bottom.withTrimmedLeft(kHeaderW));
    viewport.setBounds(r);
    const int rows = static_cast<int>(session.project.tracks.size());
    content->setSize(viewport.getMaximumVisibleWidth(), std::max(r.getHeight(), rows * kRowH + 90));
    const double visible = (getWidth() - kHeaderW) / state.pxPerBeat;
    const double total = std::max(session.endBeat() + 32.0, state.scroll + visible);
    hbar.setRangeLimits(0, total, juce::dontSendNotification);
    hbar.setCurrentRange(state.scroll, visible, juce::dontSendNotification);
}

void ArrangeView::scrollBarMoved(juce::ScrollBar*, double start) {
    state.scroll = std::max(0.0, start);
    content->repaint();
    ruler->repaint();
}

void ArrangeView::timerCallback() {
    const double beat = session.engine.positionBeats();
    if (std::abs(beat - lastPlayhead) < 1e-6) return;
    // Follow the playhead while playing.
    const double visible = (getWidth() - kHeaderW) / state.pxPerBeat;
    if (session.engine.isPlaying() && (beat > state.scroll + visible * 0.95 || beat < state.scroll)) {
        state.scroll = std::max(0.0, beat - visible * 0.05);
        resized();
        content->repaint();
        ruler->repaint();
    } else {
        auto strip = [&](double b) { return static_cast<int>(kHeaderW + (b - state.scroll) * state.pxPerBeat) - 8; };
        content->repaint(strip(lastPlayhead), 0, 18, content->getHeight());
        content->repaint(strip(beat), 0, 18, content->getHeight());
        ruler->repaint(strip(lastPlayhead) - kHeaderW, 0, 18, kRulerH);
        ruler->repaint(strip(beat) - kHeaderW, 0, 18, kRulerH);
    }
    lastPlayhead = beat;
}

}  // namespace daw
