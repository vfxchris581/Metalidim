#include "ExportBar.h"

#include "Theme.h"

using namespace mdm;

class ExportBar::DragHandle : public juce::Component, public juce::SettableTooltipClient {
public:
    explicit DragHandle(ExportBar& o) : owner(o) { setMouseCursor(juce::MouseCursor::DraggingHandCursor); setTooltip("Drag into your DAW's arrangement"); }
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat().reduced(1);
        g.setColour(theme::accent);
        g.fillRoundedRectangle(r, 5);
        g.setColour(juce::Colours::white);
        g.setFont(juce::FontOptions(13.0f, juce::Font::bold));
        g.drawText(juce::String::fromUTF8("\xe2\x87\xb5  Drag MIDI"), getLocalBounds(), juce::Justification::centred);
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        if (dragging || e.getDistanceFromDragStart() < 6) return;
        auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("Metalidim Drag");
        dir.createDirectory();
        auto f = dir.getChildFile(owner.suggestedName() + ".mid");
        juce::String err;
        if (!owner.writeMidi(f, err)) { juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Drag MIDI", err); return; }
        dragging = true;
        juce::DragAndDropContainer::performExternalDragDropOfFiles({f.getFullPathName()}, false, this, [this] { dragging = false; });
    }
    void mouseUp(const juce::MouseEvent&) override { dragging = false; }

private:
    ExportBar& owner;
    bool dragging = false;
};

ExportBar::ExportBar(AppState& s) : state(s) {
    scope.addItemList({"Whole song", "Selected section", "Selected section's fill"}, 1);
    scope.setSelectedItemIndex(0, juce::dontSendNotification);
    group.addItemList({"All instruments", "Kick (double bass)", "Snare", "Hi-hat", "Cymbals", "Toms"}, 1);
    group.setSelectedItemIndex(0, juce::dontSendNotification);
    format.addItemList({"MIDI type 1", "MIDI type 0"}, 1);
    format.setSelectedItemIndex(0, juce::dontSendNotification);
    split.setTooltip("Type 1 only: separate kick, snare, hi-hat, cymbal and tom tracks");
    grid.setTooltip("Export grid positions without humanized micro-timing");
    exportBtn.onClick = [this] {
        chooser = std::make_unique<juce::FileChooser>("Export MIDI", juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                                                                         .getChildFile(suggestedName() + ".mid"), "*.mid");
        chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [this](const juce::FileChooser& fc) {
            auto f = fc.getResult();
            if (f == juce::File()) return;
            juce::String err;
            if (!writeMidi(f.withFileExtension("mid"), err)) juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Export", err);
        });
    };
    drag = std::make_unique<DragHandle>(*this);
    for (juce::Component* c : std::initializer_list<juce::Component*>{&scope, &group, &format, &split, &grid, &exportBtn, drag.get()}) addAndMakeVisible(c);
}

ExportBar::~ExportBar() = default;

juce::String ExportBar::suggestedName() const {
    juce::String n = juce::String(state.song.title).isEmpty() ? juce::String("Metalidim") : juce::String(state.song.title);
    if (scope.getSelectedItemIndex() > 0 && state.hasSection())
        n << " - " << state.selectedSection + 1 << " " << sectionTypeName(state.song.sections[static_cast<size_t>(state.selectedSection)].type);
    if (scope.getSelectedItemIndex() == 2) n << " fill";
    if (group.getSelectedItemIndex() > 0) n << " - " << group.getText();
    return juce::File::createLegalFileName(n);
}

bool ExportBar::writeMidi(const juce::File& f, juce::String& error) const {
    if (state.song.sections.empty()) { error = "Nothing to export yet."; return false; }
    Song song = state.song;
    // Instrument group filter (e.g. drag only the double-bass part onto its own track).
    const int gi = group.getSelectedItemIndex();
    const TrackGroup groups[] = {TrackGroup::Count, TrackGroup::Kick, TrackGroup::Snare, TrackGroup::HiHat, TrackGroup::Cymbals, TrackGroup::Toms};
    for (auto& sec : song.sections) {
        std::vector<Hit> keep;
        for (const auto& h : sec.hits) {
            if (gi > 0 && groupOf(h.art) != groups[gi]) continue;
            if (!state.isAudible(h.art)) continue;  // respect mute/solo
            keep.push_back(h);
        }
        sec.hits = std::move(keep);
    }
    MidiExportOptions o;
    o.format = format.getSelectedItemIndex() == 1 ? 0 : 1;
    o.splitTracks = split.getToggleState() && o.format == 1;
    o.humanized = !grid.getToggleState();
    o.trackName = std::string("Metalidim ") + (gi > 0 ? group.getText().toStdString() : "Drums");
    const int sc = scope.getSelectedItemIndex();
    if (sc >= 1) {
        if (!state.hasSection()) { error = "Select a section first."; return false; }
        o.firstSection = o.lastSection = state.selectedSection;
    }
    if (sc == 2) {
        const auto& sec = state.song.sections[static_cast<size_t>(state.selectedSection)];
        Tick last = -1;
        for (const auto& h : sec.hits) if (h.flags & kFlagFill) last = std::max(last, h.gridTick);
        if (last < 0) { error = "This section has no fill."; return false; }
        const Tick bar = song.timeSigOf(static_cast<size_t>(state.selectedSection)).ticksPerBar();
        const Tick barStart = last / bar * bar;
        Tick first = last;
        for (const auto& h : sec.hits) if ((h.flags & kFlagFill) && h.gridTick >= barStart) first = std::min(first, h.gridTick);
        o.rangeStart = first / kSixteenth * kSixteenth;
        o.rangeEnd = barStart + bar;
    }
    try {
        MidiExportStats st;
        auto bytes = exportMidi(song, state.map, o, &st);
        if (st.notesWritten == 0) { error = "The selection contains no notes."; return false; }
        if (!writeFile(f.getFullPathName().toStdString(), bytes)) { error = "Cannot write " + f.getFullPathName(); return false; }
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    }
    return true;
}

void ExportBar::paint(juce::Graphics& g) {
    g.fillAll(theme::glassPanel);
    g.setColour(theme::outline);
    g.fillRect(0, 0, getWidth(), 1);
}

void ExportBar::resized() {
    auto r = getLocalBounds().reduced(8, 6);
    drag->setBounds(r.removeFromRight(130));
    r.removeFromRight(8);
    exportBtn.setBounds(r.removeFromRight(110));
    r.removeFromRight(8);
    scope.setBounds(r.removeFromLeft(180));
    r.removeFromLeft(6);
    group.setBounds(r.removeFromLeft(160));
    r.removeFromLeft(6);
    format.setBounds(r.removeFromLeft(110));
    r.removeFromLeft(6);
    split.setBounds(r.removeFromLeft(100));
    grid.setBounds(r.removeFromLeft(100));
}
