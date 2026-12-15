#pragma once
// MIDI export and drag-and-drop into the DAW: whole song, the selected section, or its fill;
// all instruments or one group (kick/double bass, snare, hi-hat, cymbals, toms); type 0/1, split tracks.
#include <juce_gui_extra/juce_gui_extra.h>

#include "AppState.h"
#include "metalidim/Midi.h"

class ExportBar : public juce::Component {
public:
    explicit ExportBar(AppState& s);
    ~ExportBar() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    // Writes the current selection to a MIDI file; returns false and sets `error` on failure.
    bool writeMidi(const juce::File& f, juce::String& error) const;
    juce::String suggestedName() const;

private:
    class DragHandle;
    AppState& state;
    juce::ComboBox scope, group, format;
    juce::ToggleButton split{"Split tracks"}, grid{"Quantized"};
    juce::TextButton exportBtn{"Export MIDI..."};
    std::unique_ptr<DragHandle> drag;
    std::unique_ptr<juce::FileChooser> chooser;
};
