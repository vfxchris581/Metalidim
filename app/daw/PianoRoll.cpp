#include "PianoRoll.h"

#include "../src/Theme.h"

namespace daw {

namespace {
constexpr int kKeysW = 96, kToolH = 30, kVelH = 60;
const char* gmName(int n) {
    switch (n) {
        case 35: case 36: return "Kick";
        case 37: return "Side Stick";
        case 38: return "Snare";
        case 40: return "Snare Rim";
        case 41: return "Floor Tom 2";
        case 42: return "HH Closed";
        case 43: return "Floor Tom 1";
        case 44: return "HH Pedal";
        case 45: return "Tom 3";
        case 46: return "HH Open";
        case 47: return "Tom 2";
        case 48: return "Tom 1";
        case 49: return "Crash 1";
        case 50: return "Tom 1 Hi";
        case 51: return "Ride";
        case 52: return "China";
        case 53: return "Ride Bell";
        case 55: return "Splash";
        case 57: return "Crash 2";
        case 59: return "Ride 2";
        default: return nullptr;
    }
}
bool black(int n) { const int k = n % 12; return k == 1 || k == 3 || k == 6 || k == 8 || k == 10; }
}  // namespace

PianoRoll::PianoRoll(Session& s) : session(s) {
    setWantsKeyboardFocus(true);
    gridBox.addItemList({"1/4", "1/8", "1/16", "1/32", "1/8T", "1/16T"}, 1);
    gridBox.setSelectedId(3, juce::dontSendNotification);
    gridBox.onChange = [this] {
        static const double v[] = {1, 0.5, 0.25, 0.125, 1.0 / 3, 1.0 / 6};
        snap = v[gridBox.getSelectedItemIndex()];
    };
    addAndMakeVisible(gridBox);
    closeBtn.onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible(closeBtn);
    expandBtn.setTooltip("Open the note editor in its own large window");
    expandBtn.onClick = [this] { if (onExpand) onExpand(); };
    addAndMakeVisible(expandBtn);
    snapBtn.setClickingTogglesState(true);
    snapBtn.setToggleState(true, juce::dontSendNotification);
    snapBtn.setTooltip("Snap notes to the grid (off: 1/64 steps)");
    snapBtn.onClick = [this] { snapOn = snapBtn.getToggleState(); };
    addAndMakeVisible(snapBtn);
    title.setColour(juce::Label::textColourId, theme::text);
    title.setFont(juce::FontOptions(13.0f, juce::Font::bold));
    addAndMakeVisible(title);
}

Clip* PianoRoll::clip() {
    auto* t = session.track(ti);
    if (!t || ci < 0 || ci >= static_cast<int>(t->clips.size())) return nullptr;
    return &working;
}

void PianoRoll::setClip(int track, int c) {
    ti = track;
    ci = c;
    selection.clear();
    if (auto* t = session.track(ti); t && ci >= 0 && ci < static_cast<int>(t->clips.size())) {
        working = *t->clips[static_cast<size_t>(ci)];
        title.setText(t->name + "  /  " + working.name, juce::dontSendNotification);
        int lo = 127, hi = 0;
        for (const auto& n : working.notes) { lo = std::min(lo, n.note); hi = std::max(hi, n.note); }
        topNote = working.notes.empty() ? (drumNames() ? 60 : 84) : std::min(127, hi + 4);
        scroll = 0;
        const int w = std::max(200, gridArea().getWidth());
        pxPerBeat = std::max(12.0, w / std::max(1.0, working.length));
    }
    repaint();
}

bool PianoRoll::drumNames() const {
    auto* t = const_cast<Session&>(session).track(ti);
    return t && (t->type == TrackType::Drums || (t->instrument && t->instrument->builtinId == "drumkit"));
}

juce::Rectangle<int> PianoRoll::gridArea() const { return getLocalBounds().withTrimmedTop(kToolH).withTrimmedLeft(kKeysW).withTrimmedBottom(kVelH); }
juce::Rectangle<int> PianoRoll::velArea() const { return getLocalBounds().removeFromBottom(kVelH).withTrimmedLeft(kKeysW); }
float PianoRoll::xOf(double b) const { return static_cast<float>(gridArea().getX() + (b - scroll) * pxPerBeat); }
double PianoRoll::beatAt(float x) const { return scroll + (x - static_cast<float>(gridArea().getX())) / pxPerBeat; }
float PianoRoll::yOf(int note) const { return static_cast<float>(gridArea().getY()) + static_cast<float>(topNote - note) * rowH; }
int PianoRoll::noteAt(float y) const { return juce::jlimit(0, 127, topNote - static_cast<int>(std::floor((y - static_cast<float>(gridArea().getY())) / rowH))); }

void PianoRoll::resized() {
    auto top = getLocalBounds().removeFromTop(kToolH).reduced(6, 4);
    closeBtn.setBounds(top.removeFromRight(64));
    top.removeFromRight(6);
    if (expandBtn.isVisible()) { expandBtn.setBounds(top.removeFromRight(66)); top.removeFromRight(8); }
    gridBox.setBounds(top.removeFromRight(80));
    top.removeFromRight(4);
    snapBtn.setBounds(top.removeFromRight(52));
    title.setBounds(top);
}

void PianoRoll::paint(juce::Graphics& g) {
    g.fillAll(theme::bg.withAlpha(0.96f));
    g.setColour(theme::panel);
    g.fillRect(getLocalBounds().removeFromTop(kToolH));
    if (!clip()) {
        g.setColour(theme::textDim);
        g.drawText("Double-click a MIDI clip to edit its notes", getLocalBounds(), juce::Justification::centred);
        return;
    }
    const auto ga = gridArea();
    const bool drums = drumNames();
    // Keys + rows.
    for (int n = topNote; yOf(n) < ga.getBottom() && n >= 0; --n) {
        const float y = yOf(n);
        g.setColour(black(n) ? theme::bg : theme::panel.withAlpha(0.7f));
        g.fillRect(static_cast<float>(ga.getX()), y, static_cast<float>(ga.getWidth()), rowH);
        g.setColour(black(n) ? juce::Colour(0xff1d1e22) : juce::Colour(0xffd8d8dc));
        g.fillRect(0.0f, y, static_cast<float>(kKeysW - 2), rowH - 1);
        g.setColour(black(n) ? theme::textDim : juce::Colours::black);
        g.setFont(juce::FontOptions(std::min(11.0f, rowH - 1)));
        juce::String label = juce::MidiMessage::getMidiNoteName(n, true, true, 4);
        if (drums && gmName(n)) label = juce::String(gmName(n)) + " " + juce::String(n);
        if (drums || n % 12 == 0 || rowH >= 12) g.drawText(label, 4, static_cast<int>(y), kKeysW - 8, static_cast<int>(rowH), juce::Justification::centredLeft);
    }
    g.saveState();
    g.reduceClipRegion(ga.getUnion(velArea()));
    const double bar = session.project.beatsPerBar();
    for (double b = std::floor(scroll / snap) * snap; xOf(b) < ga.getRight(); b += snap) {
        const bool isBar = std::abs(std::fmod(b + 1e-9, bar)) < 1e-6, isBeat = std::abs(b - std::round(b)) < 1e-6;
        g.setColour(isBar ? theme::gridBar : isBeat ? theme::gridBeat : theme::gridSub);
        g.fillRect(xOf(b), static_cast<float>(ga.getY()), 1.0f, static_cast<float>(ga.getHeight() + kVelH));
    }
    g.setColour(juce::Colours::black.withAlpha(0.45f));
    g.fillRect(juce::Rectangle<float>(xOf(working.length), static_cast<float>(ga.getY()), 4000.0f, static_cast<float>(ga.getHeight())));
    const auto va = velArea();
    g.setColour(theme::panel);
    g.fillRect(va);
    std::vector<bool> sel(working.notes.size(), false);
    for (int i : selection) if (i >= 0 && i < static_cast<int>(sel.size())) sel[static_cast<size_t>(i)] = true;
    for (size_t i = 0; i < working.notes.size(); ++i) {
        const auto& n = working.notes[i];
        const auto r = juce::Rectangle<float>(xOf(n.start), yOf(n.note) + 1, std::max(3.0f, static_cast<float>(n.length * pxPerBeat)), rowH - 2);
        const auto c = theme::accent.interpolatedWith(juce::Colours::white, 0.15f).withMultipliedBrightness(0.55f + 0.45f * n.velocity / 127.0f);
        g.setColour(c);
        g.fillRoundedRectangle(r, 2);
        g.setColour(sel[i] ? juce::Colours::white : juce::Colours::black.withAlpha(0.6f));
        g.drawRoundedRectangle(r, 2, sel[i] ? 1.5f : 1.0f);
        const float vh = (kVelH - 8) * n.velocity / 127.0f;
        g.setColour(sel[i] ? juce::Colours::white : c);
        g.fillRect(xOf(n.start), va.getBottom() - 4 - vh, 3.0f, vh);
    }
    if (drag == Drag::Band) {
        g.setColour(theme::accent2.withAlpha(0.15f));
        g.fillRect(band);
        g.setColour(theme::accent2);
        g.drawRect(band, 1.0f);
    }
    // Playhead (clip-relative).
    const double ph = session.engine.positionBeats() - working.start;
    if (ph >= 0 && ph <= working.length) {
        g.setColour(theme::accent2);
        g.fillRect(xOf(ph), static_cast<float>(ga.getY()), 1.5f, static_cast<float>(ga.getHeight()));
    }
    g.restoreState();
    g.setColour(theme::textDim);
    g.setFont(juce::FontOptions(10.0f));
    g.drawText("VELOCITY", 4, va.getY() + 4, kKeysW - 8, 12, juce::Justification::left);
}

int PianoRoll::hitNote(juce::Point<float> p, bool& edge) const {
    for (int i = static_cast<int>(working.notes.size()) - 1; i >= 0; --i) {
        const auto& n = working.notes[static_cast<size_t>(i)];
        const auto r = juce::Rectangle<float>(xOf(n.start), yOf(n.note), std::max(3.0f, static_cast<float>(n.length * pxPerBeat)), rowH);
        if (r.contains(p)) { edge = p.x > r.getRight() - 6; return i; }
    }
    return -1;
}

void PianoRoll::commit() {
    if (!clip()) return;
    session.replaceClip(ti, ci, working);
    repaint();
}

void PianoRoll::mouseDown(const juce::MouseEvent& e) {
    grabKeyboardFocus();
    if (!clip()) return;
    anchor = e.position;
    const auto p = e.position;
    if (velArea().contains(p.toInt())) {
        session.checkpoint("Velocity");
        drag = Drag::Velocity;
        mouseDrag(e);
        return;
    }
    if (!gridArea().contains(p.toInt())) {
        if (p.x < kKeysW && p.y > kToolH) {  // keyboard: audition
            auto& col = session.engine.midiInput();
            const int n = noteAt(p.y);
            auto on = juce::MidiMessage::noteOn(1, n, static_cast<juce::uint8>(100));
            on.setTimeStamp(juce::Time::getMillisecondCounterHiRes() * 0.001);
            col.addMessageToQueue(on);
            auto off = juce::MidiMessage::noteOff(1, n);
            off.setTimeStamp(juce::Time::getMillisecondCounterHiRes() * 0.001 + 0.2);
            col.addMessageToQueue(off);
        }
        return;
    }
    bool edge = false;
    const int hit = hitNote(p, edge);
    if (e.mods.isPopupMenu()) {
        if (hit >= 0) { session.checkpoint("Delete note"); working.notes.erase(working.notes.begin() + hit); selection.clear(); commit(); }
        return;
    }
    if (hit < 0) {
        if (e.mods.isShiftDown()) { drag = Drag::Band; band = {p, p}; selection.clear(); repaint(); return; }
        // Add a note.
        session.checkpoint("Add note");
        MidiNote n;
        const double sn = effectiveSnap();
        n.start = std::max(0.0, std::floor(beatAt(p.x) / sn) * sn);
        n.length = snap * lastLength;
        n.note = noteAt(p.y);
        n.velocity = 100;
        n.channel = working.notes.empty() ? (drumNames() ? 10 : 1) : working.notes.front().channel;
        if (n.start >= working.length) return;
        working.notes.push_back(n);
        selection = {static_cast<int>(working.notes.size()) - 1};
        drag = Drag::Resize;
        dragStart = working.notes;
        commit();
        return;
    }
    session.checkpoint(edge ? "Resize note" : "Move note");
    if (std::find(selection.begin(), selection.end(), hit) == selection.end()) {
        if (!e.mods.isCommandDown()) selection.clear();
        selection.push_back(hit);
    }
    drag = edge ? Drag::Resize : Drag::Move;
    dragStart = working.notes;
    repaint();
}

void PianoRoll::mouseDrag(const juce::MouseEvent& e) {
    if (!clip()) return;
    if (drag == Drag::Velocity) {
        const auto va = velArea();
        const int v = juce::jlimit(1, 127, static_cast<int>((va.getBottom() - 4 - e.position.y) / (kVelH - 8) * 127));
        const double b = beatAt(e.position.x);
        bool any = false;
        for (int i : selection) { working.notes[static_cast<size_t>(i)].velocity = v; any = true; }
        if (!any)
            for (auto& n : working.notes)
                if (std::abs(n.start - b) < 0.5 * snap) n.velocity = v;
        commit();
        return;
    }
    if (drag == Drag::Band) {
        band = juce::Rectangle<float>(anchor, e.position);
        selection.clear();
        for (size_t i = 0; i < working.notes.size(); ++i) {
            const auto& n = working.notes[i];
            if (band.intersects(juce::Rectangle<float>(xOf(n.start), yOf(n.note), static_cast<float>(n.length * pxPerBeat), rowH))) selection.push_back(static_cast<int>(i));
        }
        repaint();
        return;
    }
    if (drag == Drag::None) return;
    const double sn = effectiveSnap();
    const double db = std::round((e.position.x - anchor.x) / pxPerBeat / sn) * sn;
    const int dn = static_cast<int>(std::round((anchor.y - e.position.y) / rowH));
    for (int i : selection) {
        auto& n = working.notes[static_cast<size_t>(i)];
        const auto& o = dragStart[static_cast<size_t>(i)];
        if (drag == Drag::Move) {
            n.start = juce::jlimit(0.0, std::max(0.0, working.length - sn), o.start + db);
            n.note = juce::jlimit(0, 127, o.note + dn);
        } else {
            n.length = std::max(sn, o.length + db);
            lastLength = std::max(1, static_cast<int>(std::round(n.length / snap)));
        }
    }
    commit();
}

void PianoRoll::mouseUp(const juce::MouseEvent&) { drag = Drag::None; repaint(); }

void PianoRoll::mouseDoubleClick(const juce::MouseEvent& e) {
    bool edge = false;
    const int hit = hitNote(e.position, edge);
    if (hit >= 0) {
        working.notes.erase(working.notes.begin() + hit);
        selection.clear();
        commit();
    }
}

void PianoRoll::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) {
    bool edge = false;
    const int hit = hitNote(e.position, edge);
    if (hit >= 0 && !e.mods.isCommandDown() && !e.mods.isShiftDown()) {
        auto& n = working.notes[static_cast<size_t>(hit)];
        n.velocity = juce::jlimit(1, 127, n.velocity + (w.deltaY > 0 ? 6 : -6));
        commit();
        return;
    }
    if (e.mods.isCommandDown() || e.mods.isCtrlDown()) pxPerBeat = juce::jlimit(8.0, 800.0, pxPerBeat * (w.deltaY > 0 ? 1.15 : 1 / 1.15));
    else if (e.mods.isShiftDown()) scroll = std::max(0.0, scroll - w.deltaY * 200.0 / pxPerBeat);
    else topNote = juce::jlimit(10, 127, topNote + (w.deltaY > 0 ? 3 : -3));
    repaint();
}

bool PianoRoll::keyPressed(const juce::KeyPress& k) {
    if ((k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey) && !selection.empty()) {
        session.checkpoint("Delete notes");
        std::sort(selection.rbegin(), selection.rend());
        for (int i : selection) working.notes.erase(working.notes.begin() + i);
        selection.clear();
        commit();
        return true;
    }
    if (k == juce::KeyPress('a', juce::ModifierKeys::commandModifier, 0)) {
        selection.clear();
        for (size_t i = 0; i < working.notes.size(); ++i) selection.push_back(static_cast<int>(i));
        repaint();
        return true;
    }
    if (k == juce::KeyPress('q', juce::ModifierKeys::noModifiers, 0) && !selection.empty()) {  // quantize selection
        session.checkpoint("Quantize");
        for (int i : selection) { auto& n = working.notes[static_cast<size_t>(i)]; n.start = std::round(n.start / snap) * snap; }
        commit();
        return true;
    }
    return false;
}

}  // namespace daw
