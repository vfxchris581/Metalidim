#include "metalidim/DrumMap.h"

#include <algorithm>
#include <map>
#include <stdexcept>

namespace mdm {

namespace {
using A = Articulation;

void set(DrumMap& m, A a, int note, const char* label, bool verified = true) {
    m[a] = MapEntry{note, verified && note >= 0, label};
}

DrumMap gm() {
    DrumMap m;
    m.id = "gm";
    m.name = "General MIDI";
    m.description = "General MIDI percussion map (channel 10). Works with most drum instruments in GM mode.";
    m.source = "General MIDI Level 1 percussion key map";
    m.isFactory = true;
    set(m, A::Kick, 36, "Bass Drum 1");
    set(m, A::SnareCenter, 38, "Acoustic Snare");
    set(m, A::SnareRimshot, 40, "Electric Snare");
    set(m, A::SnareSidestick, 37, "Side Stick");
    set(m, A::SnareGhost, 38, "Acoustic Snare");
    set(m, A::HiHatClosed, 42, "Closed Hi-Hat");
    set(m, A::HiHatTight, 42, "Closed Hi-Hat");
    set(m, A::HiHatOpen, 46, "Open Hi-Hat");
    set(m, A::HiHatPedal, 44, "Pedal Hi-Hat");
    set(m, A::HiHatPedalSplash, -1, "");
    set(m, A::RideBow, 51, "Ride Cymbal 1");
    set(m, A::RideBell, 53, "Ride Bell");
    set(m, A::RideEdge, 59, "Ride Cymbal 2");
    set(m, A::Crash1, 49, "Crash Cymbal 1");
    set(m, A::Crash2, 57, "Crash Cymbal 2");
    set(m, A::Crash1Choke, -1, "");
    set(m, A::Crash2Choke, -1, "");
    set(m, A::China, 52, "Chinese Cymbal");
    set(m, A::Splash, 55, "Splash Cymbal");
    set(m, A::Stack, -1, "");
    set(m, A::Tom1, 50, "High Tom");
    set(m, A::Tom2, 48, "Hi-Mid Tom");
    set(m, A::Tom3, 47, "Low-Mid Tom");
    set(m, A::FloorTom1, 43, "High Floor Tom");
    set(m, A::FloorTom2, 41, "Low Floor Tom");
    return m;
}

DrumMap superior3() {
    DrumMap m;
    m.id = "superior3";
    m.name = "Toontrack Superior Drummer 3";
    m.description = "Superior Drummer 3 default input map (core library default kit). SDX/EZX kits can differ: "
                    "check the MIDI Mapping Layout window in SD3 and edit any note here.";
    m.source = "Superior Drummer 3 default map as published by drumverter.com (122-note SD3 map) and Toontrack forum maps";
    m.isFactory = true;
    set(m, A::Kick, 36, "Kick");
    set(m, A::SnareCenter, 38, "Snare Center");
    set(m, A::SnareRimshot, 40, "Snare Rimshot");
    set(m, A::SnareSidestick, 37, "Snare Sidestick");
    set(m, A::SnareGhost, 38, "Snare Center");
    set(m, A::HiHatClosed, 42, "Hi-Hat Closed Tip");
    set(m, A::HiHatTight, 63, "Hi-Hat Tight Tip");
    set(m, A::HiHatOpen, 46, "Hi-Hat Open Edge 2");
    set(m, A::HiHatPedal, 21, "Hi-Hat Closed Pedal");
    set(m, A::HiHatPedalSplash, 23, "Hi-Hat Open Pedal");
    set(m, A::RideBow, 51, "Ride Bow Tip");
    set(m, A::RideBell, 53, "Ride Bell");
    set(m, A::RideEdge, 59, "Ride Edge");
    set(m, A::Crash1, 49, "Crash 2");
    set(m, A::Crash2, 55, "Crash 3");
    set(m, A::Crash1Choke, -1, "");   // SD3 crash mute notes vary by kit — assign in the editor
    set(m, A::Crash2Choke, -1, "");
    set(m, A::China, 52, "China 1");
    set(m, A::Splash, -1, "");        // not in the default kit; falls back to a crash
    set(m, A::Stack, -1, "");
    set(m, A::Tom1, 48, "Rack Tom 1");
    set(m, A::Tom2, 47, "Rack Tom 2");
    set(m, A::Tom3, 45, "Rack Tom 3");
    set(m, A::FloorTom1, 43, "Floor Tom 1");
    set(m, A::FloorTom2, 41, "Floor Tom 2");
    return m;
}

DrumMap ssd5() {
    DrumMap m;
    m.id = "ssd5";
    m.name = "Steven Slate Drums 5 / 5.5";
    m.description = "SSD5 default map. Kits can be remapped inside SSD5 (Map tab); edit notes here to match.";
    m.source = "SSD5 note map as published by drumverter.com";
    m.isFactory = true;
    set(m, A::Kick, 36, "Kick");
    set(m, A::SnareCenter, 38, "Snare");
    set(m, A::SnareRimshot, 40, "Snare Rimshot");
    set(m, A::SnareSidestick, 37, "Side Stick");
    set(m, A::SnareGhost, 38, "Snare");
    set(m, A::HiHatClosed, 42, "Hi-Hat Closed Tip");
    set(m, A::HiHatTight, 66, "Hi-Hat Tight Tip");
    set(m, A::HiHatOpen, 63, "Hi-Hat Open 1");
    set(m, A::HiHatPedal, 44, "Hi-Hat Pedal");
    set(m, A::HiHatPedalSplash, 73, "Hi-Hat Pedal Splash");
    set(m, A::RideBow, 51, "Ride Bow Tip");
    set(m, A::RideBell, 53, "Ride Bell");
    set(m, A::RideEdge, 59, "Ride Edge");
    set(m, A::Crash1, 55, "Crash 1");
    set(m, A::Crash2, 57, "Crash 2");
    set(m, A::Crash1Choke, -1, "");
    set(m, A::Crash2Choke, -1, "");
    set(m, A::China, 31, "China 1");
    set(m, A::Splash, 50, "Splash 1");
    set(m, A::Stack, -1, "");
    set(m, A::Tom1, 48, "Rack Tom 1");
    set(m, A::Tom2, 47, "Rack Tom 2");
    set(m, A::Tom3, 45, "Rack Tom 3");
    set(m, A::FloorTom1, 43, "Floor Tom 1");
    set(m, A::FloorTom2, 41, "Floor Tom 2");
    return m;
}

DrumMap rsMonarch() {
    DrumMap m;
    m.id = "rsdrums";
    m.name = "RS Drums (Monarch Kit)";
    m.description = "RS Drums native map (The Monarch Kit). RS Drums libraries also offer a General MIDI mapping "
                    "preset — if you use it, pick the General MIDI map here instead.";
    m.source = "RS Drums Monarch note map as published by drumverter.com";
    m.isFactory = true;
    set(m, A::Kick, 24, "Kick");
    set(m, A::SnareCenter, 26, "Snare");
    set(m, A::SnareRimshot, 28, "Snare Rimshot");
    set(m, A::SnareSidestick, 30, "Side Stick");
    set(m, A::SnareGhost, 26, "Snare");
    set(m, A::HiHatClosed, 43, "Hi-Hat Closed Tip");
    set(m, A::HiHatTight, 41, "Hi-Hat Tight Tip");
    set(m, A::HiHatOpen, 46, "Hi-Hat Open 2");
    set(m, A::HiHatPedal, 40, "Hi-Hat Pedal");
    set(m, A::HiHatPedalSplash, 69, "Hi-Hat Pedal Splash");
    set(m, A::RideBow, 62, "Ride Bow Tip");
    set(m, A::RideBell, 61, "Ride Bell");
    set(m, A::RideEdge, -1, "");
    set(m, A::Crash1, 49, "Crash 1");
    set(m, A::Crash2, 54, "Crash 2");
    set(m, A::Crash1Choke, -1, "");
    set(m, A::Crash2Choke, -1, "");
    set(m, A::China, 56, "China 1");
    set(m, A::Splash, 51, "Splash 1");
    set(m, A::Stack, 60, "Stack 1");
    set(m, A::Tom1, 38, "Rack Tom 1");
    set(m, A::Tom2, 37, "Rack Tom 2");
    set(m, A::Tom3, 36, "Rack Tom 3");
    set(m, A::FloorTom1, 35, "Floor Tom 1");
    set(m, A::FloorTom2, 33, "Floor Tom 2");
    return m;
}
}  // namespace

Articulation DrumMap::fallback(Articulation a) {
    switch (a) {
        case A::SnareGhost: return A::SnareCenter;
        case A::SnareRimshot: return A::SnareCenter;
        case A::SnareSidestick: return A::SnareRimshot;
        case A::HiHatTight: return A::HiHatClosed;
        case A::HiHatPedalSplash: return A::HiHatPedal;
        case A::RideEdge: return A::RideBow;
        case A::RideBell: return A::RideBow;
        case A::Crash2: return A::Crash1;
        case A::Crash2Choke: return A::Crash1Choke;
        case A::Stack: return A::China;
        case A::China: return A::Crash2;
        case A::Splash: return A::Crash1;
        case A::Tom3: return A::Tom2;
        case A::Tom2: return A::Tom1;
        case A::FloorTom2: return A::FloorTom1;
        case A::FloorTom1: return A::Tom3;
        default: return A::Count;  // includes chokes: no substitute, the note is skipped
    }
}

int DrumMap::noteFor(Articulation a) const {
    for (int guard = 0; guard < 8 && a != A::Count; ++guard) {
        const int n = (*this)[a].note;
        if (n >= 0 && n <= 127) return n;
        a = fallback(a);
    }
    return -1;
}

bool DrumMap::articulationForNote(int note, Articulation& out) const {
    // Prefer primary articulations over aliases (ghost/tight share notes with center/closed).
    static const A order[] = {A::Kick, A::SnareCenter, A::SnareRimshot, A::SnareSidestick, A::HiHatClosed,
                              A::HiHatOpen, A::HiHatPedal, A::HiHatPedalSplash, A::HiHatTight, A::RideBow, A::RideBell,
                              A::RideEdge, A::Crash1, A::Crash2, A::Crash1Choke, A::Crash2Choke, A::China, A::Splash,
                              A::Stack, A::Tom1, A::Tom2, A::Tom3, A::FloorTom1, A::FloorTom2, A::SnareGhost};
    for (A a : order) if ((*this)[a].note == note) { out = a; return true; }
    return false;
}

void DrumMap::transpose(int semis) {
    for (auto& e : entries)
        if (e.note >= 0) e.note = std::clamp(e.note + semis, 0, 127);
}

std::vector<std::string> DrumMap::validate() const {
    std::vector<std::string> w;
    if (channel < 1 || channel > 16) w.push_back("MIDI channel must be 1-16");
    std::map<int, std::vector<A>> byNote;
    for (int i = 0; i < kArticulationCount; ++i) {
        const auto& e = entries[static_cast<size_t>(i)];
        if (e.note > 127) w.push_back(std::string(articulationName(static_cast<A>(i))) + ": note out of range");
        if (e.note >= 0) byNote[e.note].push_back(static_cast<A>(i));
    }
    for (const auto& kv : byNote) {
        if (kv.second.size() < 2) continue;
        // Expected aliases: ghost→center, tight→closed.
        bool aliasOnly = true;
        for (A a : kv.second)
            if (a != A::SnareGhost && a != A::HiHatTight && pieceOf(a) != pieceOf(kv.second.front())) aliasOnly = false;
        if (!aliasOnly) {
            std::string s = "note " + std::to_string(kv.first) + " is shared by";
            for (A a : kv.second) s += std::string(" ") + articulationName(a) + ",";
            s.pop_back();
            w.push_back(s);
        }
    }
    for (A a : {A::Kick, A::SnareCenter, A::HiHatClosed, A::Crash1})
        if (noteFor(a) < 0) w.push_back(std::string(articulationName(a)) + " has no note");
    return w;
}

Json DrumMap::toJson() const {
    Json j = Json::object();
    j["format"] = "metalidim-drum-map";
    j["version"] = 1;
    j["id"] = id;
    j["name"] = name;
    j["description"] = description;
    j["source"] = source;
    j["channel"] = channel;
    Json notes = Json::object();
    for (int i = 0; i < kArticulationCount; ++i) {
        const auto& e = entries[static_cast<size_t>(i)];
        Json n = Json::object();
        n["note"] = e.note;
        if (!e.label.empty()) n["label"] = e.label;
        if (e.verified) n["verified"] = true;
        notes[articulationId(static_cast<A>(i))] = n;
    }
    j["notes"] = notes;
    return j;
}

DrumMap DrumMap::fromJson(const Json& j) {
    if (!j.isObject() || j["format"].string() != "metalidim-drum-map")
        throw JsonError("not a Metalidim drum map file");
    DrumMap m;
    m.id = j["id"].string("custom");
    m.name = j["name"].string("Custom Map");
    m.description = j["description"].string("");
    m.source = j["source"].string("user");
    m.channel = std::clamp(j["channel"].integer(10), 1, 16);
    for (auto& e : m.entries) e = MapEntry{};
    for (const auto& kv : j["notes"].members()) {
        Articulation a;
        if (!articulationFromId(kv.first, a)) continue;  // ignore unknown articulations from newer versions
        int note = kv.second.isNumber() ? kv.second.integer(-1) : kv.second["note"].integer(-1);
        if (note > 127) throw JsonError("note out of range for " + kv.first);
        m[a].note = note < 0 ? -1 : note;
        m[a].label = kv.second["label"].string("");
        m[a].verified = kv.second["verified"].boolean(false);
    }
    return m;
}

std::vector<DrumMap> DrumMap::factoryMaps() { return {superior3(), ssd5(), rsMonarch(), gm()}; }

std::vector<std::string> DrumMap::factoryIds() {
    std::vector<std::string> ids;
    for (const auto& m : factoryMaps()) ids.push_back(m.id);
    return ids;
}

DrumMap DrumMap::factory(const std::string& id) {
    for (auto& m : factoryMaps()) if (m.id == id) return m;
    throw std::out_of_range("unknown drum map: " + id);
}

}  // namespace mdm
