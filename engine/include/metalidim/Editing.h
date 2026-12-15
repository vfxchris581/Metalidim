#pragma once
// Note-editing operations used by the MIDI editor (kept in the engine so they are unit-tested
// and identical in every front end). Indices refer to positions in the hit vector.
#include <vector>

#include "metalidim/Humanizer.h"
#include "metalidim/Types.h"

namespace mdm {
namespace edit {

// Add a user note at a grid position (replaces an existing note of the same articulation there).
size_t addNote(std::vector<Hit>& hits, Tick tick, Articulation art, int velocity, int length = kPPQ / 8);
void removeNotes(std::vector<Hit>& hits, std::vector<size_t> indices);
// Move notes in time (and optionally to another articulation row). Clamped to [0, maxTick).
void moveNotes(std::vector<Hit>& hits, const std::vector<size_t>& indices, Tick delta, Tick maxTick);
void setArticulation(std::vector<Hit>& hits, const std::vector<size_t>& indices, Articulation art);
void setVelocity(std::vector<Hit>& hits, const std::vector<size_t>& indices, int velocity);
void scaleVelocity(std::vector<Hit>& hits, const std::vector<size_t>& indices, double factor, int offset = 0);
void setLength(std::vector<Hit>& hits, const std::vector<size_t>& indices, int length);
// Snap to grid with a strength of 0..1 (1 = hard quantize). Updates both grid and performed time.
void quantize(std::vector<Hit>& hits, const std::vector<size_t>& indices, Tick grid, double strength);
// Re-run the humanizer on the selected notes only (others keep their timing and velocity).
void humanize(std::vector<Hit>& hits, const std::vector<size_t>& indices, const HumanizeContext& ctx);
// Clipboard: notes are stored relative to the earliest selected note.
std::vector<Hit> copy(const std::vector<Hit>& hits, const std::vector<size_t>& indices);
std::vector<size_t> paste(std::vector<Hit>& hits, const std::vector<Hit>& clip, Tick at, Tick maxTick);
// Re-sorts and returns the new positions of the given hits (useful after edits).
void sortKeepingSelection(std::vector<Hit>& hits, std::vector<size_t>& selection);

}  // namespace edit
}  // namespace mdm
