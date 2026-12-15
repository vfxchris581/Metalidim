#pragma once
// Standard MIDI File export (type 0 / type 1) and a strict reader used for verification and import.
#include <cstdint>
#include <string>
#include <vector>

#include "metalidim/DrumMap.h"
#include "metalidim/Song.h"

namespace mdm {

struct MidiExportOptions {
    int format = 1;              // 0 or 1
    bool splitTracks = false;    // type 1: one track per group (kick, snare, hi-hat, cymbals, toms)
    bool includeTempo = true;
    bool includeTimeSignature = true;
    bool humanized = true;       // false = export the quantized grid positions
    int fixedNoteLength = 0;     // ticks; 0 = use each note's own length
    std::string trackName = "Metalidim Drums";
    int firstSection = 0;        // export range (inclusive); lastSection < 0 = to the end
    int lastSection = -1;
    Tick rangeStart = -1;        // optional tick range inside the exported sections (e.g. a single fill)
    Tick rangeEnd = -1;
};

struct MidiExportStats {
    int notesWritten = 0;
    int notesSkippedUnmapped = 0;
    int duplicatesMerged = 0;
    int overlapsTrimmed = 0;
};

struct TempoChange { Tick tick; double bpm; };
struct MeterChange { Tick tick; TimeSignature ts; };

std::vector<uint8_t> exportMidi(const Song& song, const DrumMap& map, const MidiExportOptions& opt,
                                MidiExportStats* stats = nullptr);
bool writeFile(const std::string& path, const std::vector<uint8_t>& bytes);

// ----- Reading
struct MidiNote {
    Tick tick;
    Tick length;
    int note;
    int velocity;
    int channel;   // 0-based
    int track;
};
struct MidiFileInfo {
    int format = 0;
    int ppq = 0;
    int trackCount = 0;
    std::vector<std::string> trackNames;
    std::vector<TempoChange> tempos;
    std::vector<MeterChange> meters;
    std::vector<MidiNote> notes;
    std::vector<std::string> problems;  // structural issues found while reading
};
MidiFileInfo readMidi(const std::vector<uint8_t>& bytes);  // throws std::runtime_error on unreadable data
std::vector<uint8_t> readFileBytes(const std::string& path);

// Convert a MIDI file back into hits using a drum map (for importing grooves into the editor).
std::vector<Hit> hitsFromMidi(const MidiFileInfo& info, const DrumMap& map, int* unknownNotes = nullptr);

}  // namespace mdm
