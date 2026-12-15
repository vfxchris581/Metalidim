#pragma once
// Right panel: everything about the selected section, plus one-click variations.
#include <juce_gui_extra/juce_gui_extra.h>

#include "AppState.h"

class SectionInspector : public juce::Component, private juce::ChangeListener {
public:
    explicit SectionInspector(AppState& s);
    ~SectionInspector() override;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override { refresh(); }
    void refresh();
    void edit(const juce::String& name, const std::function<void(mdm::Section&)>& fn, bool regenerate = true);
    void setupCombo(juce::ComboBox& c, const juce::StringArray& items, std::function<void(int)> apply);

    AppState& state;
    bool refreshing = false;
    juce::Label title, summary, report;
    juce::ComboBox type, groove, blast, kick, cymbal, cymbalRate, fill;
    juce::Slider bars, bpm, fillBeats, intensity, complexity, doubleBass, blastAmt;
    juce::ToggleButton bpmOverride{"Own tempo"}, fillAtEnd{"Transition fill"}, crashOnEntry{"Crash on entry"},
        locked{"Locked"}, ownControls{"Own drummer settings"};
    juce::OwnedArray<juce::TextButton> varButtons;
    juce::TextButton regenerate{"Regenerate Section"};
    juce::OwnedArray<juce::Label> labels;
    std::vector<std::pair<juce::Label*, juce::Component*>> layoutRows;
};
