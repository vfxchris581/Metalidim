#pragma once
// Real-time playback data: the song flattened into note-on/note-off events on the musical
// (PPQ) timeline, already mapped to MIDI notes. Built on the message thread, read lock-free
// by the audio thread through an atomically swapped shared_ptr.
#include <array>
#include <memory>
#include <vector>

#include "metalidim/DrumMap.h"
#include "metalidim/Song.h"

struct PlayEvent {
    mdm::Tick tick;
    int note;           // MIDI note (mapped)
    int velocity;       // 0 = note-off
    mdm::Articulation art;
};

struct PlaybackData {
    std::vector<PlayEvent> events;       // sorted by tick, note-offs first at equal ticks
    mdm::Tick length = 0;                // song length in ticks
    std::vector<std::pair<mdm::Tick, double>> tempo;  // section tempo map (used when not host-synced)
    int channel = 10;
    std::array<int, mdm::kArticulationCount> noteOf{};  // mapped note per articulation (-1 = none)
    std::array<int, 128> articulationOf{};               // reverse map for MIDI input (-1 = none)
    mdm::Tick loopStart = 0, loopEnd = 0;  // loop region (selected section); empty = no loop
    double tickToSeconds(mdm::Tick t) const;
    double ticksForSeconds(mdm::Tick from, double seconds) const;  // fractional ticks at the tempo in force at `from`
    size_t firstEventAtOrAfter(mdm::Tick t) const;
};

std::shared_ptr<const PlaybackData> buildPlayback(const mdm::Song& song, const mdm::DrumMap& map,
                                                  const std::array<bool, mdm::kArticulationCount>& audible,
                                                  int loopSection);
