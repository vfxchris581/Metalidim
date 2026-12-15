#pragma once
// Import drum maps that DAWs and drum libraries already ship: Cubase/Nuendo drum maps (.drm),
// Studio One pitch lists (.pitchlist), Reaper MIDI note-name files (.txt) and simple CSV
// ("36,Kick"). Note names are read like sample file names ("Hi-Hat Open 2 Edge" → open hat).
#include <string>
#include <vector>

#include "metalidim/DrumMap.h"

namespace mdm {

struct NamedNote {
    int note;
    std::string name;
};

// Reads (note, name) pairs from the text of a map file. The format is detected from the
// content (and the file name as a hint). Throws JsonError if nothing usable is found.
std::vector<NamedNote> parseNoteNames(const std::string& text, const std::string& fileName = "");

struct ImportedMap {
    DrumMap map;
    std::vector<std::string> used;      // "36 Kick → Kick"
    std::vector<std::string> ignored;   // names that are not part of a metal kit (percussion, aux, …)
};

// Chooses the best note for every Metalidim articulation from the named notes.
ImportedMap drumMapFromNames(const std::vector<NamedNote>& notes, const std::string& mapName);

ImportedMap importDrumMapFile(const std::string& path);  // reads, parses and maps a file

}  // namespace mdm
