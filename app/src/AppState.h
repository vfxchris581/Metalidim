#pragma once
// Application model: the song, the active drum map, undo history, mute/solo, files and presets.
#include <juce_gui_extra/juce_gui_extra.h>

#include <array>
#include <functional>

#include "metalidim/DrumMap.h"
#include "metalidim/Project.h"
#include "metalidim/Song.h"

class AppState : public juce::ChangeBroadcaster {
public:
    AppState();

    mdm::Song song;
    mdm::DrumMap map;
    juce::File projectFile;
    bool dirty = false;
    int selectedSection = 0;
    std::array<bool, mdm::kArticulationCount> muted{};
    std::array<bool, mdm::kArticulationCount> soloed{};
    juce::UndoManager undo{0, 100};
    juce::ApplicationProperties properties;

    // Undoable song edits. `fn` mutates a copy of the song; the result is committed as one step.
    void perform(const juce::String& name, const std::function<void(mdm::Song&)>& fn, int newSelection = -1);
    // Settings changes from the control panel (not part of the undo history).
    void settingsChanged();
    std::function<void()> onSettingsEdited;  // the plugin mirrors settings into automatable parameters

    void generateNewSong(double lengthSeconds);
    void regenerateAll();
    void regenerateSection(int index);
    void applyVariation(int index, mdm::VariationOp op);
    void generateSingleGroove(mdm::SectionType type, int bars);

    void selectSection(int index);
    bool hasSection() const { return selectedSection >= 0 && selectedSection < static_cast<int>(song.sections.size()); }

    bool isAudible(mdm::Articulation a) const;

    // Files.
    bool saveProject(const juce::File& f);
    bool loadProject(const juce::File& f);
    void newProject();
    juce::String lastError;

    // Drum maps and presets (stored in the user's application-data folder).
    juce::File dataDir() const;
    juce::File mapsDir() const;
    juce::File presetsDir() const;
    std::vector<mdm::DrumMap> availableMaps() const;  // factory + user maps
    void setMap(const mdm::DrumMap& m);
    bool saveUserMap(const mdm::DrumMap& m);
    juce::StringArray presetNames() const;
    bool savePreset(const juce::String& name);
    bool loadPreset(const juce::String& name);
    bool deletePreset(const juce::String& name);

    // Time conversion with the song's tempo map.
    double tickToSeconds(mdm::Tick t) const;
    mdm::Tick secondsToTick(double s) const;

private:
    void changed(bool markDirty = true);
};
