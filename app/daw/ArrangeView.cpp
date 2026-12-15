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
        start = snapBeat(std::max(0.0, beatAt(static_cast<float>(e.x))), std::max(state.snap, 0.0));
        dragLoop = e.y > getHeight() / 2;
        if (!dragLoop) session.engine.locate(start);
        repaint();
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        const double b = snapBeat(std::max(0.0, beatAt(static_cast<float>(e.x))), std::max(state.snap, 0.0));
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
        repaint();
    }
    void resized() override {
        for (size_t i = 0; i < headers.size(); ++i) headers[i]->setBounds(0, static_cast<int>(i) * kRowH, kHeaderW, kRowH);
    }
    float xOf(double beat) const { return kHeaderW + static_cast<float>((beat - state.scroll) * state.pxPerBeat); }
    double beatAt(float x) const { return state.scroll + (x - kHeaderW) / state.pxPerBeat; }
    int rowAt(int y) const { return y / kRowH; }

    juce::Rectangle<float> clipRect(int ti, const Clip& c) const {
        const float x0 = xOf(c.start), x1 = xOf(c.end());
        return {x0, static_cast<float>(ti * kRowH + 3), std::max(4.0f, x1 - x0), static_cast<float>(kRowH - 7)};
    }

    void paint(juce::Graphics& g) override {
        const auto& p = session.project;
        const int n = static_cast<int>(p.tracks.size());
        auto lanes = getLocalBounds().withTrimmedLeft(kHeaderW);
        g.saveState();
        g.reduceClipRegion(lanes);
        // Rows and grid.
        for (int i = 0; i < n; ++i) {
            g.setColour((i == state.selTrack ? theme::panelLight : (i % 2 ? theme::panel : theme::bg)).withAlpha(i == state.selTrack ? 0.55f : 0.42f));
            g.fillRect(kHeaderW, i * kRowH, getWidth() - kHeaderW, kRowH);
        }
        const double bar = p.beatsPerBar();
        for (double b = std::floor(state.scroll / bar) * bar; xOf(b) < getWidth(); b += 1.0) {
            const bool isBar = std::abs(std::fmod(b, bar)) < 1e-6;
            if (!isBar && state.pxPerBeat < 10) continue;
            g.setColour(isBar ? theme::gridBar.withAlpha(0.8f) : theme::gridBeat.withAlpha(0.6f));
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
            for (size_t c = 0; c < t.clips.size(); ++c) paintClip(g, i, *t.clips[c], i == state.selTrack && static_cast<int>(c) == state.selClip);
        }
        if (n == 0 || dropHighlight) {
            g.setColour(theme::textDim);
            g.setFont(juce::FontOptions(14.0f));
            g.drawText(n == 0 ? "Add a track from the Track menu, or drop audio / MIDI files here" : "Drop to import",
                       lanes.withTop(n * kRowH).withHeight(60), juce::Justification::centred);
        }
        // Playhead.
        g.setColour(theme::accent2);
        g.fillRect(xOf(session.engine.positionBeats()), 0.0f, 1.5f, static_cast<float>(getHeight()));
        g.restoreState();
    }

    void paintGenerator(juce::Graphics& g, int row, const Track& t) {
        // The generated song, drawn like clips: one block per section with a mini drum pattern.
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
        auto r = clipRect(row, c);
        if (r.getRight() < kHeaderW || r.getX() > getWidth()) return;
        const auto col = c.colour.isTransparent() ? theme::accent : c.colour;
        g.setColour(col.withAlpha(0.28f));
        g.fillRoundedRectangle(r, 3);
        auto head = r.removeFromTop(14);
        g.setColour(col.withAlpha(0.85f));
        g.fillRoundedRectangle(head, 3);
        g.setColour(juce::Colours::white);
        g.setFont(juce::FontOptions(10.5f, juce::Font::bold));
        g.drawText(c.name, head.reduced(4, 0), juce::Justification::centredLeft, true);
        g.setColour(col.brighter(0.4f));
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
            const float mid = r.getCentreY(), amp = r.getHeight() * 0.48f;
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
                const float h = std::min(1.0f, peak) * amp;
                g.fillRect(static_cast<float>(x), mid - h, 1.0f, std::max(1.0f, h * 2));
            }
        } else {
            g.setColour(theme::accent);
            g.drawText("Missing file", r, juce::Justification::centred);
        }
        g.setColour(selected ? juce::Colours::white : col.withAlpha(0.9f));
        g.drawRoundedRectangle(clipRect(row, c), 3, selected ? 2.0f : 1.0f);
    }

    // ---- mouse ----
    enum class Mode { None, Move, Resize, TrimStart };
    bool hitClip(juce::Point<int> p, int& ti, int& ci, Mode& hitMode) const {
        ti = rowAt(p.y);
        const auto* t = ti >= 0 && ti < static_cast<int>(session.project.tracks.size()) ? &session.project.tracks[static_cast<size_t>(ti)] : nullptr;
        if (!t || p.x < kHeaderW) return false;
        for (int i = static_cast<int>(t->clips.size()) - 1; i >= 0; --i) {
            const auto r = clipRect(ti, *t->clips[static_cast<size_t>(i)]);
            if (!r.contains(p.toFloat())) continue;
            ci = i;
            hitMode = p.x > r.getRight() - 7 ? Mode::Resize : (p.x < r.getX() + 7 && t->clips[static_cast<size_t>(i)]->kind == Clip::Kind::Audio ? Mode::TrimStart : Mode::Move);
            return true;
        }
        return false;
    }
    void mouseMove(const juce::MouseEvent& e) override {
        int ti, ci;
        Mode m;
        if (hitClip(e.getPosition(), ti, ci, m)) setMouseCursor(m == Mode::Move ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::LeftRightResizeCursor);
        else setMouseCursor(juce::MouseCursor::NormalCursor);
    }
    void mouseDown(const juce::MouseEvent& e) override {
        grabKeyboardFocus();
        mode = Mode::None;
        external = false;
        checkpointed = false;
        int ti = rowAt(e.y), ci = -1;
        Mode m = Mode::None;
        const bool hit = hitClip(e.getPosition(), ti, ci, m);
        if (ti >= 0 && ti < static_cast<int>(session.project.tracks.size())) state.selTrack = ti;
        state.selClip = hit ? ci : -1;
        if (hit) {
            mode = m;
            original = *session.project.tracks[static_cast<size_t>(ti)].clips[static_cast<size_t>(ci)];
            dragTrack = ti;
            dragClip = ci;
            if (e.mods.isPopupMenu()) { clipMenu(ti, ci); mode = Mode::None; }
        } else if (e.mods.isPopupMenu() && session.track(ti) && session.track(ti)->type != TrackType::Audio) {
            juce::PopupMenu m2;
            m2.addItem(1, "New MIDI clip here");
            const double beat = snapBeat(beatAt(static_cast<float>(e.x)), std::max(1.0, state.snap));
            m2.showMenuAsync({}, [this, ti, beat](int r) {
                if (r == 1) { const int c = session.addMidiClip(ti, beat, session.project.beatsPerBar()); if (state.openClip) state.openClip(ti, c); }
            });
        }
        if (state.repaintAll) state.repaintAll();
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        if (mode == Mode::None || e.getDistanceFromDragStart() < 3) return;
        auto* t = session.track(dragTrack);
        if (!t || dragClip >= static_cast<int>(t->clips.size())) return;
        // Dragging a clip out of the window: export it (MIDI clips as .mid, audio as its file).
        if (mode == Mode::Move && !external && !getParentComponent()->getLocalBounds().contains(getParentComponent()->getLocalPoint(this, e.getPosition()))) {
            external = true;
            const auto f = original.kind == Clip::Kind::Midi ? session.writeClipMidi(original) : original.file;
            if (f.existsAsFile()) juce::DragAndDropContainer::performExternalDragDropOfFiles({f.getFullPathName()}, false, this);
            return;
        }
        if (external) return;
        if (!checkpointed) { session.checkpoint(mode == Mode::Move ? "Move clip" : "Resize clip"); checkpointed = true; }
        const double d = e.getDistanceFromDragStartX() / state.pxPerBeat;
        const double sn = e.mods.isShiftDown() ? 0.0 : state.snap;
        const double bpm = session.project.bpm;
        Clip c = original;
        if (mode == Mode::Move) {
            c.start = std::max(0.0, snapBeat(original.start + d, sn));
            const int target = rowAt(e.y);
            auto* tt = session.track(target);
            if (tt && target != dragTrack && compatible(tt->type, t->type)) {
                session.project.tracks[static_cast<size_t>(dragTrack)].clips.erase(t->clips.begin() + dragClip);
                tt->clips.push_back(std::make_shared<Clip>(c));
                dragTrack = target;
                dragClip = static_cast<int>(tt->clips.size()) - 1;
                state.selTrack = target;
                state.selClip = dragClip;
                session.changed();
                return;
            }
        } else if (mode == Mode::Resize) {
            if (c.kind == Clip::Kind::Midi) {
                const double end = std::max(original.start + std::max(sn, 0.25), snapBeat(original.end() + d, sn));
                c.length = end - c.start;
            } else if (c.audio) {
                const double avail = c.audio->audio.getNumSamples() / c.audio->sampleRate - c.offsetSec;
                c.lengthSec = juce::jlimit(0.05, avail, original.lengthSec + d * 60.0 / bpm);
                c.length = c.lengthSec * bpm / 60.0;
            }
        } else if (mode == Mode::TrimStart && c.audio) {
            double ns = std::max(0.0, snapBeat(original.start + d, sn));
            double delta = (ns - original.start) * 60.0 / bpm;
            delta = juce::jlimit(-original.offsetSec, original.lengthSec - 0.05, delta);
            c.start = original.start + delta * bpm / 60.0;
            c.offsetSec = original.offsetSec + delta;
            c.lengthSec = original.lengthSec - delta;
            c.length = c.lengthSec * bpm / 60.0;
        }
        session.replaceClip(dragTrack, dragClip, c);
    }
    void mouseUp(const juce::MouseEvent&) override { mode = Mode::None; }
    void mouseDoubleClick(const juce::MouseEvent& e) override {
        int ti, ci = -1;
        Mode m;
        if (hitClip(e.getPosition(), ti, ci, m)) {
            if (session.project.tracks[static_cast<size_t>(ti)].clips[static_cast<size_t>(ci)]->kind == Clip::Kind::Midi && state.openClip) state.openClip(ti, ci);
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
        if (e.mods.isCommandDown() || e.mods.isCtrlDown()) {
            const double anchor = beatAt(static_cast<float>(e.x));
            state.pxPerBeat = juce::jlimit(2.0, 400.0, state.pxPerBeat * (w.deltaY > 0 ? 1.15 : 1 / 1.15));
            state.scroll = std::max(0.0, anchor - (e.x - kHeaderW) / state.pxPerBeat);
            if (state.repaintAll) state.repaintAll();
        } else if (e.mods.isShiftDown() || std::abs(w.deltaX) > std::abs(w.deltaY)) {
            const float d = std::abs(w.deltaX) > 0 ? w.deltaX : w.deltaY;
            state.scroll = std::max(0.0, state.scroll - d * 400.0 / state.pxPerBeat);
            if (state.repaintAll) state.repaintAll();
        } else {
            Component::mouseWheelMove(e, w);  // vertical scroll in the viewport
        }
    }
    bool keyPressed(const juce::KeyPress& k) override {
        if ((k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey) && state.selClip >= 0) {
            session.deleteClip(state.selTrack, state.selClip);
            state.selClip = -1;
            return true;
        }
        if (k == juce::KeyPress('d', juce::ModifierKeys::commandModifier, 0) && state.selClip >= 0) { duplicate(state.selTrack, state.selClip); return true; }
        return false;
    }
    void duplicate(int ti, int ci) {
        auto* t = session.track(ti);
        if (!t || ci < 0 || ci >= static_cast<int>(t->clips.size())) return;
        session.checkpoint("Duplicate clip");
        auto c = std::make_shared<Clip>(*t->clips[static_cast<size_t>(ci)]);
        c->start = c->end();
        t->clips.push_back(c);
        state.selClip = static_cast<int>(t->clips.size()) - 1;
        session.changed();
    }
    void clipMenu(int ti, int ci) {
        const auto c = *session.project.tracks[static_cast<size_t>(ti)].clips[static_cast<size_t>(ci)];
        juce::PopupMenu m;
        if (c.kind == Clip::Kind::Midi) m.addItem(1, "Edit notes");
        m.addItem(2, "Duplicate");
        m.addItem(3, "Delete");
        if (c.kind == Clip::Kind::Midi) m.addItem(4, "Export as MIDI file...");
        else m.addItem(5, "Show audio file");
        m.showMenuAsync({}, [this, ti, ci, c](int r) {
            if (r == 1 && state.openClip) state.openClip(ti, ci);
            if (r == 2) duplicate(ti, ci);
            if (r == 3) { session.deleteClip(ti, ci); state.selClip = -1; }
            if (r == 4) {
                chooser = std::make_unique<juce::FileChooser>("Export MIDI clip", juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile(c.name + ".mid"), "*.mid");
                chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [this, c](const juce::FileChooser& fc) {
                    if (fc.getResult() != juce::File()) session.writeClipMidi(c).copyFileTo(fc.getResult());
                });
            }
            if (r == 5) c.file.revealToUser();
        });
    }

    // ---- file drop ----
    bool isInterestedInFileDrag(const juce::StringArray& files) override {
        for (const auto& f : files)
            if (juce::File(f).hasFileExtension("wav;aif;aiff;flac;mp3;ogg;mid;midi")) return true;
        return false;
    }
    void fileDragEnter(const juce::StringArray&, int, int) override { dropHighlight = true; repaint(); }
    void fileDragExit(const juce::StringArray&) override { dropHighlight = false; repaint(); }
    void filesDropped(const juce::StringArray& files, int x, int y) override {
        dropHighlight = false;
        double beat = std::max(0.0, snapBeat(beatAt(static_cast<float>(x)), std::max(state.snap, 1.0)));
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
            ti = target + 1;  // several files: one track each
        }
        if (!errors.isEmpty()) juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Import", errors.joinIntoString("\n"));
        repaint();
    }

    std::vector<std::unique_ptr<Header>> headers;

private:
    Session& session;
    ArrangeState& state;
    Mode mode = Mode::None;
    Clip original;
    int dragTrack = -1, dragClip = -1;
    bool external = false, checkpointed = false, dropHighlight = false;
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
    addAndMakeVisible(zoomSlider);
    snapBox.addItemList({"Off", "1/16", "1/8", "1/4", "1/2", "Bar"}, 1);
    snapBox.setSelectedId(4, juce::dontSendNotification);
    snapBox.setTooltip("Snap clips to the grid (hold Shift while dragging for free movement)");
    snapBox.onChange = [this] {
        static const double v[] = {0, 0.25, 0.5, 1, 2, -1};
        const double x = v[snapBox.getSelectedItemIndex()];
        state.snap = x < 0 ? session.project.beatsPerBar() : x;
    };
    snapLabel.setColour(juce::Label::textColourId, theme::textDim);
    addAndMakeVisible(snapLabel);
    addAndMakeVisible(snapBox);
    session.addChangeListener(this);
    refresh();
    startTimerHz(30);
}

ArrangeView::~ArrangeView() { session.removeChangeListener(this); }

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
    g.fillRect(0, 0, kHeaderW, kRulerH);
    g.fillRect(0, getHeight() - 14, getWidth(), 14);
}

void ArrangeView::resized() {
    auto r = getLocalBounds();
    auto top = r.removeFromTop(kRulerH);
    auto corner = top.removeFromLeft(kHeaderW).reduced(6, 5);
    snapLabel.setBounds(corner.removeFromLeft(36));
    snapBox.setBounds(corner.removeFromLeft(70));
    corner.removeFromLeft(6);
    zoomSlider.setBounds(corner);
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
