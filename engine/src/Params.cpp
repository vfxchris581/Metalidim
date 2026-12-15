#include "metalidim/Params.h"

namespace mdm {

namespace {
template <typename E, size_t N>
bool lookup(const char* const (&ids)[N], const std::string& s, E& out) {
    for (size_t i = 0; i < N; ++i)
        if (s == ids[i]) { out = static_cast<E>(i); return true; }
    return false;
}

const char* const kGenreIds[] = {"heavy", "thrash", "death", "techdeath", "prog", "metalcore", "deathcore", "black",
                                 "power", "groove", "djent", "industrial", "doom", "melodeath", "grind", "hardcore"};
const char* const kGenreNames[] = {"Heavy Metal", "Thrash Metal", "Death Metal", "Technical Death Metal",
                                   "Progressive Metal", "Metalcore", "Deathcore", "Black Metal", "Power Metal",
                                   "Groove Metal", "Djent", "Industrial Metal", "Doom Metal", "Melodic Death Metal",
                                   "Grindcore", "Hardcore"};
const char* const kSectionIds[] = {"intro", "verse", "prechorus", "chorus", "bridge", "breakdown", "solo",
                                   "interlude", "outro", "ending"};
const char* const kSectionNames[] = {"Intro", "Verse", "Pre-Chorus", "Chorus", "Bridge", "Breakdown", "Solo",
                                     "Interlude", "Outro", "Ending"};
const char* const kGrooveIds[] = {"auto", "straight", "halftime", "doubletime", "skank", "dbeat", "doublebass",
                                  "gallop", "blast", "breakdown", "djent", "polyrhythm", "doom", "tomgroove"};
const char* const kGrooveNames[] = {"Auto", "Straight Beat", "Half-Time", "Double-Time", "Thrash Skank", "D-Beat",
                                    "Double Bass", "Gallop", "Blast Beat", "Breakdown", "Djent Syncopation",
                                    "Polyrhythm", "Doom", "Tom Groove"};
const char* const kBlastIds[] = {"auto", "traditional", "alternate", "bomb", "gravity", "hyper", "kick_snare",
                                 "snare_led", "cymbal_led", "hammer", "technical"};
const char* const kBlastNames[] = {"Auto", "Traditional", "Alternate", "Bomb Blast", "Gravity Blast", "Hyper Blast",
                                   "Kick/Snare Alternating", "Snare-Led", "Cymbal-Led", "Hammer Blast",
                                   "Technical Combination"};
const char* const kKickIds[] = {"auto", "groove", "16", "32", "16t", "32t", "gallop", "reverse_gallop", "alt8",
                                "bursts", "syncopated", "kick_cymbal", "variable"};
const char* const kKickNames[] = {"Auto", "Groove Kicks", "Continuous 16ths", "32nd Notes", "16th Triplets",
                                  "32nd Triplets", "Gallop", "Reverse Gallop", "Alternating 8ths", "Bursts",
                                  "Syncopated (riff-locked)", "Kick + Cymbal", "Variable Speed"};
const char* const kCymbalIds[] = {"auto", "hihat", "hihat_open", "ride", "ride_bell", "china", "crash", "stack"};
const char* const kFillIds[] = {"auto", "snare_roll", "tom_run", "kick_snare", "double_bass", "16th", "32nd",
                                "triplet", "technical", "blast_transition", "cymbal_stabs", "progressive",
                                "tom_combo", "ending"};
const char* const kFillNames[] = {"Auto", "Snare Roll", "Tom Run", "Kick/Snare Linear", "Double-Bass Fill",
                                  "16th-Note Fill", "32nd-Note Fill", "Triplet Fill", "Technical", "Blast Transition",
                                  "Cymbal Stabs", "Progressive", "Tom Combination", "Ending"};
}  // namespace

const char* genreId(Genre g) { return kGenreIds[static_cast<int>(g)]; }
const char* genreName(Genre g) { return kGenreNames[static_cast<int>(g)]; }
bool genreFromId(const std::string& s, Genre& o) { return lookup(kGenreIds, s, o); }
const char* sectionTypeId(SectionType t) { return kSectionIds[static_cast<int>(t)]; }
const char* sectionTypeName(SectionType t) { return kSectionNames[static_cast<int>(t)]; }
bool sectionTypeFromId(const std::string& s, SectionType& o) { return lookup(kSectionIds, s, o); }
const char* grooveStyleId(GrooveStyle g) { return kGrooveIds[static_cast<int>(g)]; }
const char* grooveStyleName(GrooveStyle g) { return kGrooveNames[static_cast<int>(g)]; }
bool grooveStyleFromId(const std::string& s, GrooveStyle& o) { return lookup(kGrooveIds, s, o); }
const char* blastStyleId(BlastStyle b) { return kBlastIds[static_cast<int>(b)]; }
const char* blastStyleName(BlastStyle b) { return kBlastNames[static_cast<int>(b)]; }
bool blastStyleFromId(const std::string& s, BlastStyle& o) { return lookup(kBlastIds, s, o); }
const char* kickPatternId(KickPattern k) { return kKickIds[static_cast<int>(k)]; }
const char* kickPatternName(KickPattern k) { return kKickNames[static_cast<int>(k)]; }
bool kickPatternFromId(const std::string& s, KickPattern& o) { return lookup(kKickIds, s, o); }
const char* cymbalVoiceId(CymbalVoice c) { return kCymbalIds[static_cast<int>(c)]; }
bool cymbalVoiceFromId(const std::string& s, CymbalVoice& o) { return lookup(kCymbalIds, s, o); }
const char* fillStyleId(FillStyle f) { return kFillIds[static_cast<int>(f)]; }
const char* fillStyleName(FillStyle f) { return kFillNames[static_cast<int>(f)]; }
bool fillStyleFromId(const std::string& s, FillStyle& o) { return lookup(kFillIds, s, o); }

}  // namespace mdm
