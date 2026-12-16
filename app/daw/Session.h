#pragma once
// Metalidim Studio session: the project model plus every editing operation, undo, recording,
// file I/O and mixdown export. Message thread only; changes are published to the engine.
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_formats/juce_audio_formats.h>

#include "DawEngine.h"
#include "PluginHost.h"

namespace daw {

class Session : public juce::ChangeBroadcaster {
public:
    Session(PluginHost& host, juce::AudioDeviceManager* devices);
    ~Session() override;

    PluginHost& host;
    juce::AudioDeviceManager* devices;  // null in tests and offline use
    DawEngine engine;
    Project project;
    juce::AudioFormatManager audioFormats;
    int selectedTrack = -1;
    bool dirty = false;
    juce::File projectFile() const { return project.folder.getChildFile("project.mdaw"); }

    // Call after editing `project` directly (rebuilds the engine snapshot and notifies the UI).
    void changed(bool markDirty = true);
    // Undo: take a checkpoint before an edit.
    void checkpoint(const juce::String& what);
    bool canUndo() const { return !undoStack.empty(); }
    bool canRedo() const { return !redoStack.empty(); }
    juce::String undoName() const { return undoStack.empty() ? juce::String() : undoStack.back().first; }
    void undo();
    void redo();

    // Tracks.
    int addTrack(TrackType type, const juce::String& name = {});
    void deleteTrack(int index);
    void moveTrack(int from, int to);
    Track* track(int index) { return index >= 0 && index < static_cast<int>(project.tracks.size()) ? &project.tracks[static_cast<size_t>(index)] : nullptr; }
    int indexOf(const juce::String& trackId) const;

    // Devices (track -1 = master for inserts).
    bool setInstrument(int track, const juce::String& builtinId, const juce::PluginDescription& desc, juce::String& error);
    void clearInstrument(int track);
    bool setInsert(int track, int slot, const juce::String& builtinId, const juce::PluginDescription& desc, juce::String& error);
    void removeInsert(int track, int slot);
    void setBypass(int track, int slot, bool bypass);
    std::vector<std::shared_ptr<Device>>* insertsOf(int track);

    // Clips.
    bool importAudio(int track, const juce::File& f, double beat, juce::String& error);
    bool importMidi(int track, const juce::File& f, double beat, juce::String& error);
    int addMidiClip(int track, double beat, double lengthBeats);
    void replaceClip(int track, int index, const Clip& c);
    void deleteClip(int track, int index);
    int convertGeneratorToMidi(int track, juce::String& error);  // returns the new MIDI track
    // Editing (each takes its own undo step unless noted).
    bool splitClip(int track, int index, double beat, bool takeCheckpoint = true);
    int splitAll(double beat, bool selectedTrackOnly);           // razor across tracks; returns clips split
    bool glueClips(int track, std::vector<int> indices, juce::String& error);
    int insertClip(int track, const Clip& c);                    // no checkpoint
    Clip* clipAt(int track, int index);
    // Drum generator -> editable parts (one per section) on the same track; GEN is switched off.
    bool printGenerator(int track, juce::String& error);
    // Range tool operations on [start, end) of tracks first..last.
    void splitRange(double start, double end, int first, int last);
    void deleteRange(double start, double end, int first, int last);
    void deleteTime(double start, double end);  // removes the time on every track and closes the gap
    static Clip trimmed(const Clip& c, double start, double end, double bpm);  // part of an event inside [start, end)
    void quantize(int track, int index, double grid, double strength);
    juce::File writeClipMidi(const Clip& c) const;              // temporary .mid for drag-out
    std::shared_ptr<const AudioData> loadAudio(const juce::File& f, juce::String& error);

    // Transport.
    void play();
    bool setClickSample(bool accent, const juce::File& f, juce::String& error);
    void stop();
    bool toggleRecord(juce::String& error);
    bool isRecording() const { return engine.isRecording(); }

    // Files.
    void newProject();
    bool saveAs(const juce::File& folder, juce::String& error);
    bool save(juce::String& error) { return saveAs(project.folder, error); }
    bool open(const juce::File& mdawOrFolder, juce::String& error);
    static juce::File defaultProjectsDir();
    bool exportMixdown(const juce::File& wav, juce::String& error, const std::function<bool(double)>& progress = {});
    double endBeat() const;

    // Hardware MIDI output for tracks with "MIDI out" on.
    bool setMidiOutput(const juce::String& identifier);
    juce::String midiOutputId() const { return midiOutput ? midiOutput->getIdentifier() : juce::String(); }

    std::function<void(const juce::String&)> onMessage;  // status line text

private:
    std::shared_ptr<Device> makeDevice(const juce::String& builtinId, const juce::PluginDescription& desc, juce::String& error);
    std::shared_ptr<MetalidimProcessor> makeGenerator();
    void rebuildSnapshot();
    void reloadAudioClips();
    juce::var deviceToVar(const Device& d) const;
    std::shared_ptr<Device> deviceFromVar(const juce::var& v);
    void ensureFolder();
    juce::Colour nextColour();

    struct State { std::vector<Track> tracks; std::vector<std::shared_ptr<Device>> master; double bpm; int num, den; bool loop; double ls, le; };
    State capture() const;
    void restore(const State& s);
    std::vector<std::pair<juce::String, State>> undoStack, redoStack;

    juce::TimeSliceThread writerThread{"Metalidim recorder"};
    std::unique_ptr<juce::MidiOutput> midiOutput;
    int takeCounter = 0;
};

}  // namespace daw
