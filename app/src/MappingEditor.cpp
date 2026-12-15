#include "MappingEditor.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include "Theme.h"

using namespace mdm;

namespace {
juce::String noteName(int n) { return n < 0 ? juce::String("-") : juce::MidiMessage::getMidiNoteName(n, true, true, 3); }
}

class MappingEditor::Row : public juce::Component {
public:
    explicit Row(MappingEditor& o) : owner(o) {
        note.setSliderStyle(juce::Slider::IncDecButtons);
        note.setTextBoxStyle(juce::Slider::TextBoxLeft, false, 44, 20);
        note.setRange(-1, 127, 1);
        note.onValueChange = [this] {
            if (updating) return;
            owner.working[art()].note = static_cast<int>(note.getValue());
            owner.working[art()].verified = false;
            owner.working.isFactory = false;
            noteLabel.setText(noteName(static_cast<int>(note.getValue())), juce::dontSendNotification);
            owner.refreshWarnings();
        };
        label.onTextChange = [this] { owner.working[art()].label = label.getText().toStdString(); };
        label.setEditable(true);
        label.setColour(juce::Label::outlineColourId, theme::outline);
        test.setButtonText("Test");
        test.onClick = [this] { if (owner.audition) owner.audition(art(), 110); };
        for (juce::Component* c : std::initializer_list<juce::Component*>{&name, &note, &noteLabel, &label, &status, &test}) addAndMakeVisible(c);
        noteLabel.setColour(juce::Label::textColourId, theme::textDim);
    }
    void set(int r) {
        row = r;
        updating = true;
        const auto& e = owner.working[art()];
        name.setText(articulationName(art()), juce::dontSendNotification);
        note.setValue(e.note, juce::dontSendNotification);
        noteLabel.setText(noteName(e.note), juce::dontSendNotification);
        label.setText(juce::String(e.label), juce::dontSendNotification);
        juce::String st;
        if (e.note < 0) {
            const int fb = owner.working.noteFor(art());
            st = fb >= 0 ? "uses " + juce::String(fb) : "not played";
        } else st = e.verified ? "verified" : "custom";
        status.setText(st, juce::dontSendNotification);
        status.setColour(juce::Label::textColourId, e.verified ? theme::good : theme::textDim);
        updating = false;
    }
    void resized() override {
        auto r = getLocalBounds().reduced(4, 2);
        name.setBounds(r.removeFromLeft(150));
        note.setBounds(r.removeFromLeft(110));
        noteLabel.setBounds(r.removeFromLeft(50));
        test.setBounds(r.removeFromRight(50));
        status.setBounds(r.removeFromRight(80));
        label.setBounds(r.reduced(4, 0));
    }

private:
    Articulation art() const { return static_cast<Articulation>(row); }
    MappingEditor& owner;
    int row = 0;
    bool updating = false;
    juce::Label name, noteLabel, label, status;
    juce::Slider note;
    juce::TextButton test;
};

MappingEditor::MappingEditor(AppState& s, std::function<void(Articulation, int)> a) : state(s), audition(std::move(a)) {
    presets = state.availableMaps();
    for (size_t i = 0; i < presets.size(); ++i)
        presetBox.addItem(juce::String(presets[i].name) + (presets[i].isFactory ? "" : "  (user)"), static_cast<int>(i) + 1);
    presetBox.onChange = [this] {
        const int i = presetBox.getSelectedItemIndex();
        if (i >= 0) loadInto(presets[static_cast<size_t>(i)]);
    };
    nameEditor.onTextChange = [this] { working.name = nameEditor.getText().toStdString(); };
    channel.setSliderStyle(juce::Slider::IncDecButtons);
    channel.setRange(1, 16, 1);
    channel.setTextBoxStyle(juce::Slider::TextBoxLeft, false, 36, 20);
    channel.onValueChange = [this] { working.channel = static_cast<int>(channel.getValue()); };
    list.setModel(this);
    list.setRowHeight(28);
    apply.setColour(juce::TextButton::buttonColourId, theme::accent);
    apply.onClick = [this] { state.setMap(working); };
    saveBtn.onClick = [this] {
        if (working.isFactory || working.id.empty() || working.id == "superior3" || working.id == "ssd5" || working.id == "rsdrums" || working.id == "gm") {
            working.id = juce::File::createLegalFileName(nameEditor.getText().trim().toLowerCase().replaceCharacter(' ', '-')).toStdString();
            if (working.id.empty()) working.id = "custom-map";
            working.isFactory = false;
        }
        if (state.saveUserMap(working)) {
            presets = state.availableMaps();
            presetBox.clear(juce::dontSendNotification);
            for (size_t i = 0; i < presets.size(); ++i)
                presetBox.addItem(juce::String(presets[i].name) + (presets[i].isFactory ? "" : "  (user)"), static_cast<int>(i) + 1);
            state.setMap(working);
        } else {
            juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Save map", state.lastError);
        }
    };
    importBtn.onClick = [this] {
        chooser = std::make_unique<juce::FileChooser>("Import drum map", juce::File(), "*.mdmap;*.json");
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this](const juce::FileChooser& fc) {
            if (fc.getResult() == juce::File()) return;
            try { auto m = loadDrumMap(fc.getResult().getFullPathName().toStdString()); m.isFactory = false; loadInto(m); }
            catch (const std::exception& e) { juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Import", e.what()); }
        });
    };
    exportBtn.onClick = [this] {
        chooser = std::make_unique<juce::FileChooser>("Export drum map", juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                                                                             .getChildFile(juce::File::createLegalFileName(juce::String(working.name)) + ".mdmap"), "*.mdmap");
        chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [this](const juce::FileChooser& fc) {
            if (fc.getResult() == juce::File()) return;
            try { saveDrumMap(fc.getResult().withFileExtension("mdmap").getFullPathName().toStdString(), working); }
            catch (const std::exception& e) { juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Export", e.what()); }
        });
    };
    downBtn.onClick = [this] { working.transpose(-12); working.isFactory = false; list.updateContent(); list.repaint(); refreshWarnings(); };
    upBtn.onClick = [this] { working.transpose(12); working.isFactory = false; list.updateContent(); list.repaint(); refreshWarnings(); };
    warnings.setColour(juce::Label::textColourId, theme::accent2);
    warnings.setFont(juce::FontOptions(12.0f));
    sourceLabel.setColour(juce::Label::textColourId, theme::textDim);
    sourceLabel.setFont(juce::FontOptions(11.0f));
    for (juce::Component* c : std::initializer_list<juce::Component*>{&presetBox, &nameEditor, &channel, &list, &apply, &saveBtn, &importBtn,
                                                                     &exportBtn, &downBtn, &upBtn, &warnings, &sourceLabel})
        addAndMakeVisible(c);
    loadInto(state.map);
    for (size_t i = 0; i < presets.size(); ++i) if (presets[i].id == state.map.id) presetBox.setSelectedItemIndex(static_cast<int>(i), juce::dontSendNotification);
    setSize(720, 640);
}

void MappingEditor::loadInto(const DrumMap& m) {
    working = m;
    nameEditor.setText(juce::String(m.name), juce::dontSendNotification);
    channel.setValue(m.channel, juce::dontSendNotification);
    sourceLabel.setText(juce::String(m.description) + (m.source.empty() ? "" : "  Source: " + juce::String(m.source)), juce::dontSendNotification);
    list.updateContent();
    list.repaint();
    refreshWarnings();
}

void MappingEditor::refreshWarnings() {
    auto w = working.validate();
    warnings.setText(w.empty() ? juce::String("No conflicts.") : juce::String(w.front()) + (w.size() > 1 ? " (+" + juce::String(w.size() - 1) + " more)" : ""),
                     juce::dontSendNotification);
}

juce::Component* MappingEditor::refreshComponentForRow(int row, bool, juce::Component* existing) {
    auto* r = dynamic_cast<Row*>(existing);
    if (row < 0 || row >= kArticulationCount) { delete existing; return nullptr; }
    if (!r) { delete existing; r = new Row(*this); }
    r->set(row);
    return r;
}

void MappingEditor::paint(juce::Graphics& g) { g.fillAll(theme::panel); }

void MappingEditor::resized() {
    auto r = getLocalBounds().reduced(12);
    auto top = r.removeFromTop(28);
    presetBox.setBounds(top.removeFromLeft(260));
    top.removeFromLeft(8);
    nameEditor.setBounds(top.removeFromLeft(200));
    top.removeFromLeft(8);
    channel.setBounds(top.removeFromLeft(110));
    r.removeFromTop(4);
    sourceLabel.setBounds(r.removeFromTop(34));
    auto bottom = r.removeFromBottom(30);
    apply.setBounds(bottom.removeFromRight(130));
    bottom.removeFromRight(6);
    saveBtn.setBounds(bottom.removeFromRight(130));
    bottom.removeFromRight(6);
    exportBtn.setBounds(bottom.removeFromLeft(80));
    bottom.removeFromLeft(6);
    importBtn.setBounds(bottom.removeFromLeft(80));
    bottom.removeFromLeft(6);
    downBtn.setBounds(bottom.removeFromLeft(74));
    bottom.removeFromLeft(6);
    upBtn.setBounds(bottom.removeFromLeft(74));
    r.removeFromBottom(4);
    warnings.setBounds(r.removeFromBottom(20));
    list.setBounds(r);
}
