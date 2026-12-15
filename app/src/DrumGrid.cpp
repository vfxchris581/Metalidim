#include "DrumGrid.h"

#include "Theme.h"
#include "metalidim/Editing.h"
#include "metalidim/Meter.h"

using namespace mdm;

namespace {
constexpr int kHeaderW = 132;
constexpr int kRowH = 17;
constexpr int kVelH = 84;
constexpr int kToolH = 34;
const Articulation kRowOrder[] = {
    Articulation::Crash1, Articulation::Crash2, Articulation::Crash1Choke, Articulation::Crash2Choke, Articulation::China,
    Articulation::Stack, Articulation::Splash, Articulation::RideBell, Articulation::RideBow, Articulation::RideEdge,
    Articulation::HiHatOpen, Articulation::HiHatClosed, Articulation::HiHatTight, Articulation::HiHatPedal,
    Articulation::HiHatPedalSplash, Articulation::Tom1, Articulation::Tom2, Articulation::Tom3, Articulation::SnareRimshot,
    Articulation::SnareCenter, Articulation::SnareGhost, Articulation::SnareSidestick, Articulation::FloorTom1,
    Articulation::FloorTom2, Articulation::Kick};
}  // namespace

DrumGrid::DrumGrid(AppState& s) : state(s) {
    for (auto a : kRowOrder) rows.push_back(a);
    setWantsKeyboardFocus(true);
    addAndMakeVisible(hscroll);
    hscroll.addListener(this);
    hscroll.setAutoHide(false);

    gridBox.addItemList({"1/4", "1/8", "1/16", "1/32", "1/8T", "1/16T", "1/32T"}, 1);
    gridBox.setSelectedItemIndex(2, juce::dontSendNotification);
    gridBox.onChange = [this] { repaint(); };
    lengthBox.addItemList({"Len 1/64", "Len 1/32", "Len 1/16", "Len 1/8", "Len 1/4"}, 1);
    lengthBox.setTextWhenNothingSelected("Note length");
    lengthBox.onChange = [this] {
        const int len[] = {kPPQ / 16, kPPQ / 8, kPPQ / 4, kPPQ / 2, kPPQ};
        if (lengthBox.getSelectedItemIndex() >= 0) applyLength(len[lengthBox.getSelectedItemIndex()]);
        lengthBox.setSelectedItemIndex(-1, juce::dontSendNotification);
    };
    zoom.setSliderStyle(juce::Slider::LinearHorizontal);
    zoom.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    zoom.setRange(0.01, 0.4, 0.001);
    zoom.setSkewFactor(0.4);
    zoom.setValue(pxPerTick, juce::dontSendNotification);
    zoom.setTooltip("Zoom");
    zoom.onValueChange = [this] { pxPerTick = zoom.getValue(); updateScroll(); repaint(); };
    strength.setSliderStyle(juce::Slider::LinearHorizontal);
    strength.setTextBoxStyle(juce::Slider::TextBoxRight, false, 40, 18);
    strength.setRange(0, 100, 1);
    strength.setValue(100, juce::dontSendNotification);
    strength.setTooltip("Quantize strength (%)");
    quantizeBtn.onClick = [this] { quantizeSelection(); };
    humanizeBtn.onClick = [this] { humanizeSelection(); };
    velUp.onClick = [this] { velocityStep(8); };
    velDown.onClick = [this] { velocityStep(-8); };
    delBtn.onClick = [this] { deleteSelection(); };
    copyBtn.onClick = [this] { copySelection(); };
    pasteBtn.onClick = [this] { paste(); };
    allBtn.onClick = [this] { selectAll(); };
    undoBtn.onClick = [this] { state.undo.undo(); };
    redoBtn.onClick = [this] { state.undo.redo(); };
    for (juce::Component* c : std::initializer_list<juce::Component*>{&gridBox, &lengthBox, &zoom, &strength, &quantizeBtn, &humanizeBtn,
                                                                     &velUp, &velDown, &delBtn, &copyBtn, &pasteBtn, &allBtn,
                                                                     &undoBtn, &redoBtn})
        addAndMakeVisible(c);
    quantizeBtn.setTooltip("Quantize selected notes (or the whole section) to the grid");
    humanizeBtn.setTooltip("Re-humanize the selected notes with the current humanization settings");
    state.addChangeListener(this);
}

DrumGrid::~DrumGrid() { state.removeChangeListener(this); }

void DrumGrid::changeListenerCallback(juce::ChangeBroadcaster*) {
    const auto* sec = section();
    const size_t count = sec ? sec->hits.size() : 0;
    if (state.selectedSection != shownSection || count != shownCount) selection.clear();
    if (state.selectedSection != shownSection) hscroll.setCurrentRangeStart(0);
    shownSection = state.selectedSection;
    shownCount = count;
    updateScroll();
    repaint();
}

const Section* DrumGrid::section() const {
    return state.hasSection() ? &state.song.sections[static_cast<size_t>(state.selectedSection)] : nullptr;
}
Tick DrumGrid::sectionLength() const { return state.hasSection() ? state.song.sectionLength(static_cast<size_t>(state.selectedSection)) : kPPQ * 4; }

juce::Rectangle<int> DrumGrid::headerArea() const { return {0, kToolH, kHeaderW, getHeight() - kToolH - kVelH - 12}; }
juce::Rectangle<int> DrumGrid::gridArea() const { return {kHeaderW, kToolH, getWidth() - kHeaderW, getHeight() - kToolH - kVelH - 12}; }
juce::Rectangle<int> DrumGrid::velocityArea() const { return {kHeaderW, getHeight() - kVelH - 12, getWidth() - kHeaderW, kVelH}; }

float DrumGrid::xForTick(Tick t) const {
    return static_cast<float>(gridArea().getX()) + static_cast<float>((static_cast<double>(t) - hscroll.getCurrentRangeStart()) * pxPerTick);
}
Tick DrumGrid::tickForX(float x) const {
    return static_cast<Tick>((x - static_cast<float>(gridArea().getX())) / pxPerTick + hscroll.getCurrentRangeStart());
}
float DrumGrid::yForRow(int r) const {
    const auto g = gridArea();
    const float rh = juce::jmin(static_cast<float>(kRowH), static_cast<float>(g.getHeight()) / static_cast<float>(rows.size()));
    return static_cast<float>(g.getY()) + rh * static_cast<float>(r);
}
int DrumGrid::rowForY(float y) const {
    const auto g = gridArea();
    const float rh = juce::jmin(static_cast<float>(kRowH), static_cast<float>(g.getHeight()) / static_cast<float>(rows.size()));
    return juce::jlimit(0, static_cast<int>(rows.size()) - 1, static_cast<int>((y - static_cast<float>(g.getY())) / rh));
}
int DrumGrid::rowOf(Articulation a) const {
    for (size_t i = 0; i < rows.size(); ++i) if (rows[i] == a) return static_cast<int>(i);
    return 0;
}

Tick DrumGrid::gridStep() const {
    const Tick st[] = {kPPQ, kPPQ / 2, kPPQ / 4, kPPQ / 8, kPPQ / 3, kPPQ / 6, kPPQ / 12};
    return st[juce::jlimit(0, 6, gridBox.getSelectedItemIndex())];
}
Tick DrumGrid::snap(Tick t) const { const Tick g = gridStep(); return (t + g / 2) / g * g; }

void DrumGrid::updateScroll() {
    const double len = static_cast<double>(sectionLength());
    const double visible = gridArea().getWidth() / pxPerTick;
    hscroll.setRangeLimits(0, juce::jmax(len, 1.0));
    hscroll.setCurrentRange(hscroll.getCurrentRangeStart(), juce::jmin(visible, len));
}

void DrumGrid::resized() {
    auto t = getLocalBounds().removeFromTop(kToolH).reduced(6, 5);
    auto place = [&](juce::Component& c, int w) { c.setBounds(t.removeFromLeft(w)); t.removeFromLeft(4); };
    place(gridBox, 70);
    place(zoom, 90);
    place(quantizeBtn, 70);
    place(strength, 90);
    place(humanizeBtn, 74);
    place(velDown, 46);
    place(velUp, 46);
    place(lengthBox, 100);
    place(allBtn, 70);
    place(copyBtn, 46);
    place(pasteBtn, 48);
    place(delBtn, 54);
    place(undoBtn, 46);
    place(redoBtn, 46);
    hscroll.setBounds(kHeaderW, getHeight() - 12, getWidth() - kHeaderW, 12);
    updateScroll();
}

void DrumGrid::setPlayhead(Tick abs) {
    Tick local = -1;
    if (state.hasSection()) {
        const Tick start = state.song.sectionStart(static_cast<size_t>(state.selectedSection));
        if (abs >= start && abs < start + sectionLength()) local = abs - start;
    }
    if (local != playhead) { playhead = local; repaint(gridArea()); }
}

int DrumGrid::noteAt(juce::Point<float> p) const {
    const auto* sec = section();
    if (!sec || !gridArea().toFloat().contains(p)) return -1;
    const int r = rowForY(p.y);
    const float rh = yForRow(1) - yForRow(0);
    for (size_t i = 0; i < sec->hits.size(); ++i) {
        const auto& h = sec->hits[i];
        if (rowOf(h.art) != r) continue;
        const float x = xForTick(h.tick);
        if (std::abs(p.x - x) <= juce::jmax(4.0f, rh * 0.35f)) return static_cast<int>(i);
    }
    return -1;
}

std::vector<size_t> DrumGrid::effectiveSelection() const {
    if (!selection.empty()) return selection;
    std::vector<size_t> all;
    if (const auto* sec = section()) for (size_t i = 0; i < sec->hits.size(); ++i) all.push_back(i);
    return all;
}

void DrumGrid::commit(const juce::String& name, std::vector<Hit> hits, std::vector<size_t> newSel) {
    if (!state.hasSection()) return;
    edit::sortKeepingSelection(hits, newSel);
    const int i = state.selectedSection;
    state.perform(name, [i, h = std::move(hits)](Song& s) { s.sections[static_cast<size_t>(i)].hits = h; });
    selection = std::move(newSel);
    shownCount = section() ? section()->hits.size() : 0;
    repaint();
}

void DrumGrid::paint(juce::Graphics& g) {
    // The editor paints the background art behind; keep the grid see-through.
    g.setColour(theme::glassPanel);
    g.fillRect(getLocalBounds().removeFromTop(kToolH));
    const auto ga = gridArea();
    const auto* sec = section();
    const float rh = yForRow(1) - yForRow(0);

    // Row headers with mute/solo.
    for (size_t r = 0; r < rows.size(); ++r) {
        const float y = yForRow(static_cast<int>(r));
        const auto a = rows[r];
        const bool inKit = true;
        g.setColour((r % 2) ? theme::glassRow : theme::panel.brighter(0.03f).withAlpha(0.50f));
        g.fillRect(0.0f, y, static_cast<float>(getWidth()), rh);
        g.setColour(theme::glassPanel);
        g.fillRect(0.0f, y, static_cast<float>(kHeaderW), rh);
        g.setColour(theme::forGroup(groupOf(a)).withAlpha(inKit ? 1.0f : 0.4f));
        g.fillRect(2.0f, y + 2, 3.0f, rh - 4);
        g.setColour(state.isAudible(a) ? theme::text : theme::textDim);
        g.setFont(juce::FontOptions(juce::jmin(12.0f, rh - 4)));
        g.drawText(articulationName(a), 8, static_cast<int>(y), kHeaderW - 50, static_cast<int>(rh), juce::Justification::centredLeft, true);
        const auto ai = static_cast<size_t>(a);
        auto mRect = juce::Rectangle<float>(kHeaderW - 40.0f, y + 1, 18.0f, rh - 2);
        auto sRect = juce::Rectangle<float>(kHeaderW - 20.0f, y + 1, 18.0f, rh - 2);
        g.setColour(state.muted[ai] ? theme::accent : theme::panelLight);
        g.fillRoundedRectangle(mRect, 2);
        g.setColour(state.soloed[ai] ? theme::evil : theme::panelLight);
        g.fillRoundedRectangle(sRect, 2);
        g.setColour(theme::text);
        g.setFont(juce::FontOptions(10.0f));
        g.drawText("M", mRect, juce::Justification::centred);
        g.drawText("S", sRect, juce::Justification::centred);
    }

    g.saveState();
    g.reduceClipRegion(ga.getUnion(velocityArea()));
    // Grid lines.
    const TimeSignature ts = state.hasSection() ? state.song.timeSigOf(static_cast<size_t>(state.selectedSection)) : TimeSignature{};
    const Meter meter(ts);
    const Tick len = sectionLength();
    const Tick step = gridStep();
    const Tick firstVisible = juce::jmax<Tick>(0, tickForX(static_cast<float>(ga.getX())) / step * step);
    const Tick lastVisible = juce::jmin(len, tickForX(static_cast<float>(ga.getRight())) + step);
    if (step * pxPerTick >= 3.0) {
        for (Tick t = firstVisible; t <= lastVisible; t += step) {
            const Tick inBar = t % meter.barTicks();
            juce::Colour c = theme::gridSub;
            if (inBar == 0) c = theme::gridBar;
            else for (Tick p : meter.pulses()) if (p == inBar) c = theme::gridBeat;
            g.setColour(c);
            g.fillRect(xForTick(t), static_cast<float>(ga.getY()), inBar == 0 ? 1.5f : 1.0f, static_cast<float>(ga.getHeight() + kVelH));
        }
    }
    // Bar numbers.
    g.setColour(theme::textDim);
    g.setFont(juce::FontOptions(10.0f));
    for (Tick t = 0; t < len; t += meter.barTicks())
        if (xForTick(t) >= ga.getX() - 1) g.drawText(juce::String(t / meter.barTicks() + 1), static_cast<int>(xForTick(t)) + 3, ga.getY(), 30, 12, juce::Justification::left);
    // Area after the section end.
    g.setColour(juce::Colours::black.withAlpha(0.35f));
    g.fillRect(juce::Rectangle<float>(xForTick(len), static_cast<float>(ga.getY()), static_cast<float>(getWidth()), static_cast<float>(ga.getHeight() + kVelH)));

    // Notes.
    const auto va = velocityArea();
    g.setColour(theme::glassPanel);
    g.fillRect(va);
    if (sec) {
        const auto& hits = (drag == Drag::Move || drag == Drag::Velocity) ? dragHits : sec->hits;
        std::vector<bool> sel(hits.size(), false);
        for (size_t i : selection) if (i < sel.size()) sel[i] = true;
        for (size_t i = 0; i < hits.size(); ++i) {
            const auto& h = hits[i];
            int row = rowOf(h.art);
            Tick t = h.tick;
            if (drag == Drag::Move && sel[i]) { t += dragDelta; row = juce::jlimit(0, static_cast<int>(rows.size()) - 1, row + dragRowDelta); }
            const float x = xForTick(t);
            if (x < ga.getX() - 20 || x > ga.getRight() + 20) continue;
            const float y = yForRow(row);
            const float v = static_cast<float>(h.velocity) / 127.0f;
            auto c = theme::forGroup(groupOf(h.art));
            if (h.art == Articulation::SnareGhost || h.velocity < 60) c = c.withAlpha(0.55f);
            if (h.flags & kFlagGrace) c = c.withAlpha(0.45f);
            if (!state.isAudible(h.art)) c = c.withSaturation(0.0f).withAlpha(0.35f);
            const float w = juce::jmax(5.0f, static_cast<float>(h.length * pxPerTick));
            auto rect = juce::Rectangle<float>(x, y + 2, juce::jmin(w, 14.0f + 10.0f * v), rh - 4);
            g.setColour(c.withMultipliedBrightness(0.55f + 0.45f * v));
            g.fillRoundedRectangle(rect, 2.0f);
            if (sel[i]) { g.setColour(juce::Colours::white); g.drawRoundedRectangle(rect.expanded(1), 2.0f, 1.5f); }
            // Grid position marker when humanization moved the note.
            if (h.tick != h.gridTick && pxPerTick > 0.04) {
                g.setColour(juce::Colours::white.withAlpha(0.25f));
                g.fillRect(xForTick(h.gridTick + (drag == Drag::Move && sel[i] ? dragDelta : 0)), y + rh - 3, 1.0f, 3.0f);
            }
            // Velocity lane.
            const float vh = v * static_cast<float>(va.getHeight() - 6);
            g.setColour(sel[i] ? juce::Colours::white : c);
            g.fillRect(x, static_cast<float>(va.getBottom()) - vh, 3.0f, vh);
        }
    } else {
        g.setColour(theme::textDim);
        g.drawText("Generate a song or add a section to start editing", ga, juce::Justification::centred);
    }
    if (drag == Drag::Band) {
        g.setColour(theme::accent2.withAlpha(0.15f));
        g.fillRect(band);
        g.setColour(theme::accent2);
        g.drawRect(band, 1.0f);
    }
    if (playhead >= 0) {
        g.setColour(theme::accent2);
        g.fillRect(xForTick(playhead), static_cast<float>(ga.getY()), 1.5f, static_cast<float>(ga.getHeight() + kVelH));
    }
    g.restoreState();
    g.setColour(theme::textDim);
    g.setFont(juce::FontOptions(10.0f));
    g.drawText("VELOCITY", 8, va.getY(), kHeaderW - 16, 14, juce::Justification::left);
}

void DrumGrid::mouseDown(const juce::MouseEvent& e) {
    grabKeyboardFocus();
    downPos = e.position;
    const auto* sec = section();
    if (!sec) return;
    // Mute / solo.
    if (headerArea().toFloat().contains(e.position)) {
        const int r = rowForY(e.position.y);
        const auto ai = static_cast<size_t>(rows[static_cast<size_t>(r)]);
        if (e.position.x >= kHeaderW - 40 && e.position.x < kHeaderW - 21) state.muted[ai] = !state.muted[ai];
        else if (e.position.x >= kHeaderW - 20) state.soloed[ai] = !state.soloed[ai];
        else if (onAudition) onAudition(static_cast<int>(ai), 110);
        state.sendChangeMessage();
        return;
    }
    if (velocityArea().toFloat().contains(e.position)) {
        drag = Drag::Velocity;
        dragHits = sec->hits;
        mouseDrag(e);
        return;
    }
    if (!gridArea().toFloat().contains(e.position)) return;
    const int n = noteAt(e.position);
    if (e.mods.isPopupMenu()) {
        if (n >= 0) { auto h = sec->hits; edit::removeNotes(h, {static_cast<size_t>(n)}); commit("Delete Note", h, {}); }
        return;
    }
    if (n >= 0) {
        const auto idx = static_cast<size_t>(n);
        const bool isSel = std::find(selection.begin(), selection.end(), idx) != selection.end();
        if (e.mods.isShiftDown() || e.mods.isCommandDown()) {
            if (isSel) selection.erase(std::remove(selection.begin(), selection.end(), idx), selection.end());
            else selection.push_back(idx);
        } else if (!isSel) {
            selection = {idx};
        }
        drag = Drag::Move;
        dragHits = sec->hits;
        dragDelta = 0;
        dragRowDelta = 0;
        if (onAudition) onAudition(static_cast<int>(sec->hits[idx].art), sec->hits[idx].velocity);
    } else {
        if (!e.mods.isShiftDown()) selection.clear();
        drag = Drag::NewNote;
        band = {};
    }
    repaint();
}

void DrumGrid::mouseDrag(const juce::MouseEvent& e) {
    const auto* sec = section();
    if (!sec) return;
    switch (drag) {
        case Drag::Move: {
            const Tick raw = static_cast<Tick>((e.position.x - downPos.x) / pxPerTick);
            dragDelta = e.mods.isAltDown() ? raw : (raw / gridStep()) * gridStep();
            dragRowDelta = rowForY(e.position.y) - rowForY(downPos.y);
            repaint();
            break;
        }
        case Drag::NewNote:
            if (e.position.getDistanceFrom(downPos) > 5) drag = Drag::Band;
            [[fallthrough]];
        case Drag::Band:
            if (drag == Drag::Band) {
                band = juce::Rectangle<float>(downPos, e.position);
                std::vector<size_t> sel;
                const Tick t0 = tickForX(band.getX()), t1 = tickForX(band.getRight());
                const int r0 = rowForY(band.getY()), r1 = rowForY(band.getBottom());
                for (size_t i = 0; i < sec->hits.size(); ++i) {
                    const auto& h = sec->hits[i];
                    const int r = rowOf(h.art);
                    if (h.tick >= t0 && h.tick <= t1 && r >= r0 && r <= r1) sel.push_back(i);
                }
                selection = sel;
                repaint();
            }
            break;
        case Drag::Velocity: {
            const auto va = velocityArea().toFloat();
            const int v = juce::jlimit(1, 127, static_cast<int>((va.getBottom() - e.position.y) / (va.getHeight() - 6) * 127));
            const Tick t = tickForX(e.position.x);
            const Tick tol = static_cast<Tick>(4.0 / pxPerTick);
            for (size_t i = 0; i < dragHits.size(); ++i) {
                if (std::llabs(dragHits[i].tick - t) > tol) continue;
                if (!selection.empty() && std::find(selection.begin(), selection.end(), i) == selection.end()) continue;
                dragHits[i].velocity = dragHits[i].baseVelocity = static_cast<juce::uint8>(v);
                dragHits[i].flags |= kFlagUser;
            }
            repaint();
            break;
        }
        case Drag::None: break;
    }
}

void DrumGrid::mouseUp(const juce::MouseEvent& e) {
    const auto* sec = section();
    if (!sec) { drag = Drag::None; return; }
    if (drag == Drag::Move && (dragDelta != 0 || dragRowDelta != 0)) {
        auto h = sec->hits;
        edit::moveNotes(h, selection, dragDelta, sectionLength());
        if (dragRowDelta != 0)
            for (size_t i : selection) {
                const int r = juce::jlimit(0, static_cast<int>(rows.size()) - 1, rowOf(h[i].art) + dragRowDelta);
                edit::setArticulation(h, {i}, rows[static_cast<size_t>(r)]);
            }
        commit("Move Notes", h, selection);
    } else if (drag == Drag::Velocity) {
        commit("Edit Velocity", dragHits, selection);
    } else if (drag == Drag::NewNote && gridArea().toFloat().contains(e.position)) {
        const Tick t = snap(tickForX(e.position.x));
        if (t >= 0 && t < sectionLength()) {
            const auto art = rows[static_cast<size_t>(rowForY(e.position.y))];
            auto h = sec->hits;
            const int vel = art == Articulation::SnareGhost ? 40 : 105;
            const size_t idx = edit::addNote(h, t, art, vel);
            commit("Add Note", h, {idx});
            if (onAudition) onAudition(static_cast<int>(art), vel);
        }
    }
    drag = Drag::None;
    band = {};
    repaint();
}

void DrumGrid::mouseDoubleClick(const juce::MouseEvent& e) {
    const auto* sec = section();
    const int n = noteAt(e.position);
    if (!sec || n < 0) return;
    auto h = sec->hits;
    edit::removeNotes(h, {static_cast<size_t>(n)});
    commit("Delete Note", h, {});
}

void DrumGrid::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) {
    if (e.mods.isCommandDown() || e.mods.isCtrlDown()) {
        zoom.setValue(zoom.getValue() * (w.deltaY > 0 ? 1.15 : 1.0 / 1.15));
        return;
    }
    const double delta = -(std::abs(w.deltaX) > 0.0f ? w.deltaX : w.deltaY) * 400.0 / pxPerTick * 0.1;
    hscroll.setCurrentRangeStart(hscroll.getCurrentRangeStart() + delta);
}

bool DrumGrid::keyPressed(const juce::KeyPress& k) {
    const auto mods = k.getModifiers();
    if (k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey) { deleteSelection(); return true; }
    if (mods.isCommandDown() && k.getKeyCode() == 'A') { selectAll(); return true; }
    if (mods.isCommandDown() && k.getKeyCode() == 'C') { copySelection(); return true; }
    if (mods.isCommandDown() && k.getKeyCode() == 'V') { paste(); return true; }
    if (mods.isCommandDown() && k.getKeyCode() == 'Z') { if (mods.isShiftDown()) state.undo.redo(); else state.undo.undo(); return true; }
    if (mods.isCommandDown() && k.getKeyCode() == 'Y') { state.undo.redo(); return true; }
    if (k.getKeyCode() == 'Q') { quantizeSelection(); return true; }
    if (k == juce::KeyPress::upKey) { velocityStep(mods.isShiftDown() ? 1 : 8); return true; }
    if (k == juce::KeyPress::downKey) { velocityStep(mods.isShiftDown() ? -1 : -8); return true; }
    if (k == juce::KeyPress::leftKey || k == juce::KeyPress::rightKey) {
        if (const auto* sec = section(); sec && !selection.empty()) {
            auto h = sec->hits;
            edit::moveNotes(h, selection, (k == juce::KeyPress::leftKey ? -1 : 1) * gridStep(), sectionLength());
            commit("Nudge Notes", h, selection);
        }
        return true;
    }
    return false;
}

void DrumGrid::selectAll() {
    selection.clear();
    if (const auto* sec = section()) for (size_t i = 0; i < sec->hits.size(); ++i) selection.push_back(i);
    repaint();
}
void DrumGrid::deleteSelection() {
    const auto* sec = section();
    if (!sec || selection.empty()) return;
    auto h = sec->hits;
    edit::removeNotes(h, selection);
    commit("Delete Notes", h, {});
}
void DrumGrid::copySelection() {
    if (const auto* sec = section(); sec && !selection.empty()) clipboard = edit::copy(sec->hits, selection);
}
void DrumGrid::paste() {
    const auto* sec = section();
    if (!sec || clipboard.empty()) return;
    // Paste after the current selection, or at the playhead / start of the visible area.
    Tick at = snap(static_cast<Tick>(hscroll.getCurrentRangeStart()));
    if (!selection.empty()) {
        Tick last = 0;
        for (size_t i : selection) last = std::max(last, sec->hits[i].gridTick);
        Tick first = last;
        for (size_t i : selection) first = std::min(first, sec->hits[i].gridTick);
        Tick span = 0;
        for (const auto& c : clipboard) span = std::max(span, c.gridTick);
        at = snap(first + span + gridStep());
    }
    auto h = sec->hits;
    auto sel = edit::paste(h, clipboard, at, sectionLength());
    commit("Paste", h, sel);
}
void DrumGrid::quantizeSelection() {
    const auto* sec = section();
    if (!sec) return;
    auto h = sec->hits;
    auto sel = effectiveSelection();
    edit::quantize(h, sel, gridStep(), strength.getValue() / 100.0);
    commit("Quantize", h, {});
}
void DrumGrid::humanizeSelection() {
    const auto* sec = section();
    if (!sec) return;
    auto h = sec->hits;
    auto ctx = Generator::humanizeContextFor(state.song, static_cast<size_t>(state.selectedSection));
    ctx.seed = static_cast<uint64_t>(juce::Random::getSystemRandom().nextInt64());
    edit::humanize(h, effectiveSelection(), ctx);
    commit("Humanize", h, selection);
}
void DrumGrid::velocityStep(int d) {
    const auto* sec = section();
    if (!sec || selection.empty()) return;
    auto h = sec->hits;
    edit::scaleVelocity(h, selection, 1.0, d);
    commit("Velocity", h, selection);
}
void DrumGrid::applyLength(int ticks) {
    const auto* sec = section();
    if (!sec) return;
    auto h = sec->hits;
    edit::setLength(h, effectiveSelection(), ticks);
    commit("Note Length", h, selection);
}
