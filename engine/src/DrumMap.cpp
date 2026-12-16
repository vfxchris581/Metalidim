#include "metalidim/DrumMap.h"

#include "LibraryMaps.h"

#include <algorithm>
#include <map>
#include <stdexcept>

namespace mdm {

namespace {
using A = Articulation;

std::string labelFor(const char* canon) {
    // "snare1.rimshot" → "snare1 rimshot" (the catalog slot, readable in the map editor).
    std::string s = canon ? canon : "";
    std::replace(s.begin(), s.end(), '.', ' ');
    return s;
}

std::vector<DrumMap> buildFactoryMaps() {
    std::vector<DrumMap> maps;
    for (const auto& d : detail::libraryMapData()) {
        DrumMap m;
        m.id = d.id;
        m.name = d.name;
        m.vendor = d.vendor;
        m.isFactory = true;
        m.source = std::string("Drumverter engine catalog (github.com/nullcrimson/remidi, MIT), engine '") + d.sourceId + "'";
        m.description = std::string(d.vendor) + " default note layout. Kits, expansions and library versions can differ: "
                        "press Test on each drum and correct any note, then save it as your own map.";
        for (int i = 0; i < kArticulationCount; ++i) {
            const auto idx = static_cast<size_t>(i);
            m.entries[idx] = MapEntry{d.notes[idx], d.notes[idx] >= 0, d.notes[idx] >= 0 ? labelFor(d.canon[idx]) : ""};
        }
        maps.push_back(std::move(m));
    }
    // Friendlier names for Kontakt Player libraries people look for by band or drummer.
    for (auto& m : maps) {
        if (m.id == "mixwave_archey") {
            m.name = "MixWave Lorna Shore - Austin Archey (Kontakt Player)";
            m.description = "MixWave: Lorna Shore - Austin Archey for Kontakt / Kontakt Player, default MIDI mapping preset. "
                            "Load the library in Kontakt on the Drums track (or send MIDI out to Kontakt), pick this map, "
                            "and the generated drums land on the right kit pieces. Press Test on any drum to check a note.";
        }
    }
    // IK Multimedia MODO Drum: its manual describes a mostly General MIDI layout. Not note-by-note
    // verified, so every entry is marked unverified and the description says so.
    for (const auto& base : maps) {
        if (base.id != "gm") continue;
        DrumMap m = base;
        m.id = "ik_modo_drum";
        m.name = "IK Multimedia MODO Drum (GM layout)";
        m.vendor = "IK Multimedia";
        m.source = "General MIDI layout; MODO Drum documents its note map as following General MIDI by and large";
        m.description = "MODO Drum follows General MIDI for the main kit pieces. Extra articulations differ by kit: "
                        "check MODO Drum's key map (manual, MIDI chapter), fix any note here and save it.";
        for (auto& e : m.entries) e.verified = false;
        maps.push_back(std::move(m));
        break;
    }
    // General MIDI first, then by vendor and name.
    std::stable_sort(maps.begin(), maps.end(), [](const DrumMap& a, const DrumMap& b) {
        const bool ga = a.id == "gm", gb = b.id == "gm";
        if (ga != gb) return ga;
        if (a.vendor != b.vendor) return a.vendor < b.vendor;
        return a.name < b.name;
    });
    return maps;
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
    j["vendor"] = vendor;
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
    m.vendor = j["vendor"].string("My Maps");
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

const std::vector<DrumMap>& DrumMap::factoryMaps() {
    static const std::vector<DrumMap> maps = buildFactoryMaps();
    return maps;
}

std::vector<std::string> DrumMap::factoryIds() {
    std::vector<std::string> ids;
    for (const auto& m : factoryMaps()) ids.push_back(m.id);
    return ids;
}

DrumMap DrumMap::factory(const std::string& id) {
    for (const auto& m : factoryMaps()) if (m.id == id) return m;
    throw std::out_of_range("unknown drum map: " + id);
}

}  // namespace mdm
