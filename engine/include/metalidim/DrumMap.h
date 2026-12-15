#pragma once
// Editable MIDI note mapping between Metalidim articulations and a drum library.
#include <array>
#include <string>
#include <vector>

#include "metalidim/Json.h"
#include "metalidim/Types.h"

namespace mdm {

struct MapEntry {
    int note = -1;           // -1 = not available in this library (falls back, see DrumMap::fallback)
    bool verified = false;   // true when the factory note was checked against a published map
    std::string label;       // the library's own name for the sound
};

class DrumMap {
public:
    std::string id;           // "superior3", "ssd5", "rsdrums_monarch", "gm", or a user id
    std::string name;
    std::string vendor = "My Maps";   // groups maps in menus ("Toontrack", "GetGood Drums", ...)
    std::string description;
    std::string source;       // where the factory notes come from
    int channel = 10;         // 1-based MIDI channel
    bool isFactory = false;
    std::array<MapEntry, kArticulationCount> entries{};

    MapEntry& operator[](Articulation a) { return entries[static_cast<size_t>(a)]; }
    const MapEntry& operator[](Articulation a) const { return entries[static_cast<size_t>(a)]; }

    // Resolved note for an articulation, following the fallback chain; -1 if nothing is playable.
    int noteFor(Articulation a) const;
    // The articulation used when an articulation is unmapped (Articulation::Count = none).
    static Articulation fallback(Articulation a);
    // Reverse lookup (MIDI import / analysis): the first articulation whose own note matches.
    bool articulationForNote(int note, Articulation& out) const;
    // Re-map everything: transpose all notes, e.g. for libraries that shift octaves.
    void transpose(int semitones);

    std::vector<std::string> validate() const;  // human-readable warnings
    Json toJson() const;
    static DrumMap fromJson(const Json& j);     // throws JsonError on malformed input

    static const std::vector<DrumMap>& factoryMaps();  // General MIDI + 159 library layouts
    static DrumMap factory(const std::string& id);  // throws std::out_of_range for unknown ids
    static std::vector<std::string> factoryIds();
};

}  // namespace mdm
