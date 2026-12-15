#include "Timeline.h"

#include "Theme.h"

using namespace mdm;

Timeline::Timeline(AppState& s) : state(s) {
    addAndMakeVisible(addButton);
    addButton.onClick = [this] {
        juce::PopupMenu m;
        addMenu(m, static_cast<int>(state.song.sections.size()));
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&addButton));
    };
    state.addChangeListener(this);
}

Timeline::~Timeline() { state.removeChangeListener(this); }

void Timeline::resized() { addButton.setBounds(getWidth() - 92, 8, 84, getHeight() - 16); }

float Timeline::xForTick(Tick t) const {
    const Tick total = std::max<Tick>(1, state.song.totalLength());
    const float w = static_cast<float>(getWidth() - 104);
    return 8.0f + w * static_cast<float>(t) / static_cast<float>(total);
}

juce::Rectangle<float> Timeline::blockBounds(int i) const {
    const auto& song = state.song;
    Tick start = song.sectionStart(static_cast<size_t>(i));
    Tick len = song.sectionLength(static_cast<size_t>(i));
    if (resizing && i == dragIndex) len = song.timeSigOf(static_cast<size_t>(i)).ticksPerBar() * resizeBars;
    const float x0 = xForTick(start), x1 = xForTick(start + len);
    return {x0, 8.0f, juce::jmax(6.0f, x1 - x0 - 2.0f), static_cast<float>(getHeight() - 16)};
}

int Timeline::indexAt(juce::Point<float> p) const {
    for (int i = 0; i < static_cast<int>(state.song.sections.size()); ++i)
        if (blockBounds(i).expanded(1, 0).contains(p)) return i;
    return -1;
}

void Timeline::paint(juce::Graphics& g) {
    g.fillAll(theme::glassPanel);
    const auto& song = state.song;
    if (song.sections.empty()) {
        g.setColour(theme::textDim);
        g.setFont(juce::FontOptions(14.0f));
        g.drawText("No arrangement yet - press Generate Song, Single Groove, or + Section", getLocalBounds().withTrimmedRight(100),
                   juce::Justification::centred);
        return;
    }
    for (int i = 0; i < static_cast<int>(song.sections.size()); ++i) {
        const auto& sec = song.sections[static_cast<size_t>(i)];
        auto r = blockBounds(i);
        auto c = theme::forSection(static_cast<int>(sec.type));
        const bool sel = i == state.selectedSection;
        g.setColour(sel ? c.brighter(0.25f) : c.withAlpha(0.85f));
        g.fillRoundedRectangle(r, 4.0f);
        if (sel) { g.setColour(juce::Colours::white); g.drawRoundedRectangle(r, 4.0f, 1.5f); }
        if (dragIndex == i && !resizing) { g.setColour(juce::Colours::white.withAlpha(0.3f)); g.fillRoundedRectangle(r, 4.0f); }
        g.setColour(juce::Colours::white);
        auto tr = r.reduced(6, 4);
        juce::String title = sec.name.empty() ? juce::String(sectionTypeName(sec.type)) : juce::String(sec.name);
        if (sec.locked) title = juce::String::fromUTF8("\xf0\x9f\x94\x92 ") + title;
        g.setFont(juce::FontOptions(13.0f, juce::Font::bold));
        g.drawText(title, tr.removeFromTop(16), juce::Justification::topLeft, true);
        g.setFont(juce::FontOptions(11.0f));
        const int bars = (resizing && dragIndex == i) ? resizeBars : sec.bars;
        juce::String info = juce::String(bars) + " bars";
        if (sec.hasBpm) info << "  " << juce::String(sec.bpm, 0) << " BPM";
        g.setColour(juce::Colours::white.withAlpha(0.8f));
        g.drawText(info, tr.removeFromTop(14), juce::Justification::topLeft, true);
        g.setColour(juce::Colours::white.withAlpha(0.65f));
        g.drawFittedText(juce::String(sec.summary), tr.toNearestInt(), juce::Justification::topLeft, 2);
        // Resize handle.
        g.setColour(juce::Colours::white.withAlpha(0.25f));
        g.fillRect(r.getRight() - 3, r.getY() + 6, 2.0f, r.getHeight() - 12);
    }
    if (dropIndex >= 0 && dragIndex >= 0 && !resizing) {
        float x = dropIndex < static_cast<int>(song.sections.size()) ? blockBounds(dropIndex).getX() - 2
                                                                       : blockBounds(static_cast<int>(song.sections.size()) - 1).getRight() + 1;
        g.setColour(theme::accent2);
        g.fillRect(x - 1, 4.0f, 3.0f, static_cast<float>(getHeight() - 8));
    }
    if (playhead >= 0) {
        g.setColour(theme::accent2);
        const float x = xForTick(playhead);
        g.fillRect(x, 2.0f, 2.0f, static_cast<float>(getHeight() - 4));
    }
}

void Timeline::mouseMove(const juce::MouseEvent& e) {
    int i = indexAt(e.position);
    const bool edge = i >= 0 && e.position.x > blockBounds(i).getRight() - 8;
    setMouseCursor(edge ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
}

void Timeline::mouseDown(const juce::MouseEvent& e) {
    const int i = indexAt(e.position);
    if (i < 0) {
        if (onSeek && !state.song.sections.empty()) {
            // Click on empty timeline area does nothing; seeking is done by clicking inside a section with Alt.
        }
        return;
    }
    if (e.mods.isPopupMenu()) { state.selectSection(i); showMenu(i); return; }
    if (e.mods.isAltDown() && onSeek) {
        const Tick total = state.song.totalLength();
        const float w = static_cast<float>(getWidth() - 104);
        onSeek(static_cast<Tick>((e.position.x - 8.0f) / w * static_cast<float>(total)));
        return;
    }
    state.selectSection(i);
    dragIndex = i;
    dragStartX = e.position.x;
    resizing = e.position.x > blockBounds(i).getRight() - 8;
    resizeStartBars = resizeBars = state.song.sections[static_cast<size_t>(i)].bars;
}

void Timeline::mouseDrag(const juce::MouseEvent& e) {
    if (dragIndex < 0) return;
    if (resizing) {
        const auto& song = state.song;
        const float pxPerBar = xForTick(song.timeSigOf(static_cast<size_t>(dragIndex)).ticksPerBar()) - xForTick(0);
        resizeBars = juce::jlimit(1, 256, resizeStartBars + juce::roundToInt((e.position.x - dragStartX) / juce::jmax(1.0f, pxPerBar)));
        repaint();
        return;
    }
    if (std::abs(e.position.x - dragStartX) < 6) return;
    const int n = static_cast<int>(state.song.sections.size());
    dropIndex = n;
    for (int k = 0; k < n; ++k) if (e.position.x < blockBounds(k).getCentreX()) { dropIndex = k; break; }
    repaint();
}

void Timeline::mouseUp(const juce::MouseEvent&) {
    if (dragIndex >= 0 && resizing && resizeBars != resizeStartBars) {
        const int i = dragIndex, bars = resizeBars;
        state.perform("Resize Section", [i, bars](Song& s) {
            s.sections[static_cast<size_t>(i)].bars = bars;
            Generator::generateSection(s, static_cast<size_t>(i));
            if (i > 0) Generator::generateSection(s, static_cast<size_t>(i - 1));  // its transition fill may change
        });
    } else if (dragIndex >= 0 && dropIndex >= 0 && dropIndex != dragIndex && dropIndex != dragIndex + 1) {
        const int from = dragIndex;
        const int to = dropIndex > from ? dropIndex - 1 : dropIndex;
        state.perform("Move Section", [from, to](Song& s) {
            auto sec = s.sections[static_cast<size_t>(from)];
            s.sections.erase(s.sections.begin() + from);
            s.sections.insert(s.sections.begin() + to, sec);
            // Neighbours of the old and new positions get fresh transition fills.
            for (int k : {from - 1, from, to - 1, to})
                if (k >= 0 && k < static_cast<int>(s.sections.size()) && !s.sections[static_cast<size_t>(k)].locked)
                    Generator::generateSection(s, static_cast<size_t>(k));
        }, to);
    }
    dragIndex = dropIndex = -1;
    resizing = false;
    repaint();
}

void Timeline::addMenu(juce::PopupMenu& m, int insertAt) {
    for (int t = 0; t < kSectionTypeCount; ++t) {
        m.addItem(juce::String("Add ") + sectionTypeName(static_cast<SectionType>(t)), [this, t, insertAt] {
            state.perform("Add Section", [t, insertAt](Song& s) {
                const auto type = static_cast<SectionType>(t);
                Section& added = s.addSection(type, type == SectionType::Ending ? 1 : (type == SectionType::Intro ? 4 : 8));
                Section copy = added;
                s.sections.pop_back();
                const size_t at = static_cast<size_t>(juce::jlimit(0, static_cast<int>(s.sections.size()), insertAt));
                s.sections.insert(s.sections.begin() + static_cast<long>(at), copy);
                Generator::generateSection(s, at);
                if (at > 0) Generator::generateSection(s, at - 1);
            }, insertAt);
        });
    }
}

void Timeline::showMenu(int i) {
    juce::PopupMenu m, before, after, vars;
    addMenu(before, i);
    addMenu(after, i + 1);
    m.addSubMenu("Insert before", before);
    m.addSubMenu("Insert after", after);
    m.addSeparator();
    m.addItem("Regenerate", [this, i] { state.regenerateSection(i); });
    for (int op = 0; op <= static_cast<int>(VariationOp::Alternative); ++op) {
        static const char* names[] = {"New variation", "Heavier", "Faster", "More technical", "More double bass", "More blast beats",
                                      "Change cymbals", "More fills", "More human", "Simplify", "Alternative version"};
        vars.addItem(names[op], [this, i, op] { state.applyVariation(i, static_cast<VariationOp>(op)); });
    }
    m.addSubMenu("Variation", vars);
    m.addSeparator();
    const bool locked = state.song.sections[static_cast<size_t>(i)].locked;
    m.addItem(locked ? "Unlock" : "Lock (keep on Regenerate All)", [this, i] {
        state.perform("Lock Section", [i](Song& s) { s.sections[static_cast<size_t>(i)].locked = !s.sections[static_cast<size_t>(i)].locked; });
    });
    m.addItem("Duplicate", [this, i] {
        state.perform("Duplicate Section", [i](Song& s) {
            Section copy = s.sections[static_cast<size_t>(i)];
            copy.id = s.nextSectionId++;
            s.sections.insert(s.sections.begin() + i + 1, copy);
        }, i + 1);
    });
    m.addItem("Delete", state.song.sections.size() > 1, false, [this, i] {
        state.perform("Delete Section", [i](Song& s) {
            s.sections.erase(s.sections.begin() + i);
            if (i > 0 && i - 1 < static_cast<int>(s.sections.size())) Generator::generateSection(s, static_cast<size_t>(i - 1));
        }, juce::jmax(0, i - 1));
    });
    m.showMenuAsync(juce::PopupMenu::Options());
}
