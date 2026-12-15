#include "metalidim/SampleKit.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>
#include <set>

#include "metalidim/DrumMap.h"

namespace mdm {

bool KitSlot::empty() const {
    for (const auto& l : layers) if (!l.files.empty()) return false;
    return true;
}

int SampleKitDef::sampleCount() const {
    int n = 0;
    for (const auto& s : slots) for (const auto& l : s.layers) n += static_cast<int>(l.files.size());
    return n;
}

std::vector<std::string> SampleKitDef::allFiles() const {
    std::vector<std::string> f;
    for (const auto& s : slots) for (const auto& l : s.layers) f.insert(f.end(), l.files.begin(), l.files.end());
    return f;
}

Articulation SampleKitDef::resolve(Articulation a) const {
    for (int guard = 0; guard < 8 && a != Articulation::Count; ++guard) {
        if (!(*this)[a].empty()) return a;
        a = DrumMap::fallback(a);
    }
    return Articulation::Count;
}

namespace {
std::string lower(std::string s) {
    for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
std::string normSlashes(std::string s) {
    std::replace(s.begin(), s.end(), '\\', '/');
    return s;
}
bool isAbsolute(const std::string& p) {
    if (p.empty()) return false;
    if (p[0] == '/' || p[0] == '\\') return true;
    return p.size() > 2 && std::isalpha(static_cast<unsigned char>(p[0])) && p[1] == ':';
}
std::string relativeTo(const std::string& file, const std::string& base) {
    if (base.empty()) return file;
    std::string f = normSlashes(file), b = normSlashes(base);
    if (!b.empty() && b.back() != '/') b += '/';
    if (f.compare(0, b.size(), b) == 0) return f.substr(b.size());
    return file;
}
std::string resolvePath(const std::string& p, const std::string& base) {
    if (base.empty() || isAbsolute(p)) return p;
    std::string b = normSlashes(base);
    if (!b.empty() && b.back() != '/') b += '/';
    return b + p;
}

// Lower-case tokens of the file name and its parent folder, split at non-alphanumerics and at
// letter/digit boundaries ("Tom2_v3" → tom 2 v 3).
std::vector<std::string> tokenize(const std::string& path) {
    std::string p = normSlashes(path);
    std::string file = p, parent;
    auto slash = p.find_last_of('/');
    if (slash != std::string::npos) {
        file = p.substr(slash + 1);
        auto prev = p.find_last_of('/', slash ? slash - 1 : 0);
        parent = prev == std::string::npos ? p.substr(0, slash) : p.substr(prev + 1, slash - prev - 1);
    }
    auto dot = file.find_last_of('.');
    if (dot != std::string::npos) file = file.substr(0, dot);
    // Split CamelCase ("SnareGhost", "HiHatOpen") before lower-casing.
    std::string raw = parent + " " + file, text;
    for (size_t i = 0; i < raw.size(); ++i) {
        if (i > 0 && std::isupper(static_cast<unsigned char>(raw[i])) && std::islower(static_cast<unsigned char>(raw[i - 1]))) text += ' ';
        text += raw[i];
    }
    text = lower(text);
    std::vector<std::string> out;
    std::string cur;
    auto flush = [&] { if (!cur.empty()) { out.push_back(cur); cur.clear(); } };
    for (size_t i = 0; i < text.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        if (!std::isalnum(c)) { flush(); continue; }
        if (!cur.empty() && (std::isdigit(c) != 0) != (std::isdigit(static_cast<unsigned char>(cur.back())) != 0)) flush();
        cur += static_cast<char>(c);
    }
    flush();
    return out;
}

bool isNumber(const std::string& t) { return !t.empty() && std::all_of(t.begin(), t.end(), [](char c) { return std::isdigit(static_cast<unsigned char>(c)); }); }
}  // namespace

bool isAudioFileName(const std::string& path) {
    const std::string l = lower(path);
    for (const char* ext : {".wav", ".aif", ".aiff", ".flac"}) {
        const std::string e = ext;
        if (l.size() > e.size() && l.compare(l.size() - e.size(), e.size(), e) == 0) return true;
    }
    return false;
}

std::optional<SampleGuess> guessSample(const std::string& pathOrName) {
    const auto t = tokenize(pathOrName);
    std::set<size_t> used;
    auto findAny = [&](std::initializer_list<const char*> words) -> long {
        for (size_t i = 0; i < t.size(); ++i)
            for (const char* w : words) if (t[i] == w) return static_cast<long>(i);
        return -1;
    };
    auto has = [&](std::initializer_list<const char*> words) { return findAny(words) >= 0; };
    // Number right after an instrument word ("tom 2", "crash 1").
    auto numberAfter = [&](long i) -> int {
        if (i >= 0 && static_cast<size_t>(i) + 1 < t.size() && isNumber(t[static_cast<size_t>(i) + 1])) {
            used.insert(static_cast<size_t>(i) + 1);
            return std::stoi(t[static_cast<size_t>(i) + 1]);
        }
        return -1;
    };
    using A = Articulation;
    std::optional<A> art;
    const bool choke = has({"choke", "chk", "mute", "muted", "grab", "stop"});
    const bool hatWord = has({"hihat", "hh", "hat", "hats", "hihats"}) || (has({"hi"}) && has({"hat"}));

    if (has({"china", "chinese", "chna"})) art = A::China;
    else if (has({"stack", "stax", "stacker"})) art = A::Stack;
    else if (has({"ride", "rd", "rde"}) && has({"crash"}) && !has({"edge", "bell", "bow"})) art = A::RideEdge;  // "crash ride"
    else if (has({"splash", "spl"}) && !hatWord) art = A::Splash;
    else if (hatWord) {
        const bool pedal = has({"pedal", "foot", "chick", "ped"});
        if (has({"splash", "spl"}) || (pedal && has({"open", "opn", "loose"}))) art = A::HiHatPedalSplash;
        else if (pedal) art = A::HiHatPedal;
        else if (has({"open", "opn", "half", "loose", "op"})) art = A::HiHatOpen;
        else if (has({"tight", "tgt"})) art = A::HiHatTight;
        else art = A::HiHatClosed;
    } else if (has({"ride", "rd", "rde"})) {
        if (has({"bell", "bel", "cup"})) art = A::RideBell;
        else if (has({"edge", "crash", "edg"})) art = A::RideEdge;
        else art = A::RideBow;
    } else if (const long ci = findAny({"crash", "crsh", "cr", "crsh"}); ci >= 0) {
        int n = numberAfter(ci);
        if (n < 0) n = has({"right", "r", "rt"}) ? 2 : 1;
        const bool second = n >= 2;
        art = choke ? (second ? A::Crash2Choke : A::Crash1Choke) : (second ? A::Crash2 : A::Crash1);
    } else if (has({"kick", "kik", "kck", "bd", "bassdrum", "kicks"}) || (has({"bass"}) && has({"drum"}))) {
        art = A::Kick;
    } else if (has({"snare", "snr", "sn", "sd", "sna", "snares"})) {
        if (has({"rim", "rimshot", "rs", "rims"})) art = A::SnareRimshot;
        else if (has({"side", "sidestick", "xstick", "cross", "crossstick", "xs", "stick"})) art = A::SnareSidestick;
        else if (has({"ghost", "gh", "ghst"})) art = A::SnareGhost;
        else art = A::SnareCenter;
    } else if (const long fi = findAny({"floor", "ft", "flr", "floortom"}); fi >= 0) {
        long numPos = fi;
        if (t[static_cast<size_t>(fi)] == "floor" && static_cast<size_t>(fi) + 1 < t.size() && t[static_cast<size_t>(fi) + 1] == "tom") numPos = fi + 1;
        const int n = numberAfter(numPos);
        art = n >= 2 ? A::FloorTom2 : A::FloorTom1;
    } else if (const long ti = findAny({"tom", "toms", "rack", "racktom", "rt", "tm"}); ti >= 0) {
        long numPos = ti;
        if (t[static_cast<size_t>(ti)] == "rack" && static_cast<size_t>(ti) + 1 < t.size() && t[static_cast<size_t>(ti) + 1] == "tom") numPos = ti + 1;
        const int n = numberAfter(numPos);
        if (n == 1) art = A::Tom1;
        else if (n == 2) art = A::Tom2;
        else if (n == 3) art = A::Tom3;
        else if (n == 4) art = A::FloorTom1;
        else if (n >= 5) art = A::FloorTom2;
        else if (has({"hi", "high", "hitom"})) art = A::Tom1;
        else if (has({"mid", "middle"})) art = A::Tom2;
        else if (has({"low", "lo"})) art = A::Tom3;
        else art = A::Tom2;
    }
    if (!art) return std::nullopt;

    SampleGuess g{*art, -1, -1};
    // Explicit markers: v3 / vel 3 / velocity 3 / layer 3, rr 2 / round robin 2 / alt 2.
    for (size_t i = 0; i + 1 < t.size(); ++i) {
        if (used.count(i + 1) || !isNumber(t[i + 1])) continue;
        const std::string& w = t[i];
        if (w == "v" || w == "vel" || w == "velo" || w == "velocity" || w == "layer" || w == "lyr" || w == "dyn") {
            g.velocityKey = std::stoi(t[i + 1]); used.insert(i + 1);
        } else if (w == "rr" || w == "robin" || w == "rnd" || w == "alt" || w == "var" || w == "take" || w == "hit") {
            g.roundRobin = std::stoi(t[i + 1]); used.insert(i + 1);
        }
    }
    if (g.velocityKey < 0) {
        static const std::pair<const char*, int> dyn[] = {{"ppp", 1}, {"pp", 2}, {"soft", 2}, {"light", 2}, {"gentle", 2},
                                                          {"mp", 4}, {"med", 5}, {"medium", 5}, {"mf", 5}, {"ff", 7},
                                                          {"hard", 7}, {"loud", 7}, {"heavy", 7}, {"fff", 8}, {"max", 8}};
        for (const auto& tok : t)
            for (const auto& d : dyn) if (tok == d.first) g.velocityKey = d.second;
    }
    // A remaining bare number (e.g. "Snare_03") is a variation → round robin.
    if (g.roundRobin < 0)
        for (size_t i = t.size(); i-- > 0;)
            if (!used.count(i) && isNumber(t[i]) && t[i].size() <= 3) { g.roundRobin = std::stoi(t[i]); break; }
    return g;
}

AutoMapResult autoMapSamples(const std::vector<std::string>& files, const std::string& kitName) {
    AutoMapResult r;
    r.kit.name = kitName;
    // art → velocityKey → [(rr, file)]
    std::map<int, std::map<int, std::vector<std::pair<int, std::string>>>> groups;
    for (const auto& f : files) {
        if (!isAudioFileName(f)) continue;
        auto g = guessSample(f);
        if (!g) { r.unmatched.push_back(f); continue; }
        groups[static_cast<int>(g->art)][g->velocityKey].push_back({g->roundRobin, f});
        r.mapped++;
    }
    for (auto& [ai, byVel] : groups) {
        // Files without a velocity marker join the loudest layer when others have markers.
        if (byVel.size() > 1 && byVel.count(-1)) {
            auto loose = byVel[-1];
            byVel.erase(-1);
            auto& top = byVel.rbegin()->second;
            top.insert(top.end(), loose.begin(), loose.end());
        }
        KitSlot& slot = r.kit.slots[static_cast<size_t>(ai)];
        const int n = static_cast<int>(byVel.size());
        int k = 0;
        for (auto& [key, list] : byVel) {
            std::sort(list.begin(), list.end());
            SampleLayer layer;
            layer.velLo = 127 * k / n + 1;
            layer.velHi = 127 * (k + 1) / n;
            for (auto& rf : list) layer.files.push_back(rf.second);
            slot.layers.push_back(layer);
            ++k;
            (void)key;
        }
    }
    return r;
}

Json SampleKitDef::toJson(const std::string& baseDir) const {
    Json j = Json::object();
    j["format"] = "metalidim-sample-kit";
    j["version"] = 1;
    j["name"] = name;
    Json slotsJ = Json::object();
    for (int i = 0; i < kArticulationCount; ++i) {
        const KitSlot& s = slots[static_cast<size_t>(i)];
        if (s.empty() && s.gainDb == 0 && s.pan == 0 && s.tune == 0 && s.decay == 1) continue;
        Json o = Json::object();
        o["gainDb"] = s.gainDb;
        o["pan"] = s.pan;
        o["tune"] = s.tune;
        o["decay"] = s.decay;
        Json layers = Json::array();
        for (const auto& l : s.layers) {
            Json lj = Json::object();
            lj["velLo"] = l.velLo;
            lj["velHi"] = l.velHi;
            Json fj = Json::array();
            for (const auto& f : l.files) fj.push(relativeTo(f, baseDir));
            lj["files"] = fj;
            layers.push(lj);
        }
        o["layers"] = layers;
        slotsJ[articulationId(static_cast<Articulation>(i))] = o;
    }
    j["slots"] = slotsJ;
    return j;
}

SampleKitDef SampleKitDef::fromJson(const Json& j, const std::string& baseDir) {
    if (!j.isObject() || j["format"].string() != "metalidim-sample-kit") throw JsonError("not a Metalidim sample kit");
    SampleKitDef k;
    k.name = j["name"].string("Kit");
    for (const auto& kv : j["slots"].members()) {
        Articulation a;
        if (!articulationFromId(kv.first, a)) continue;
        KitSlot& s = k[a];
        const Json& o = kv.second;
        s.gainDb = std::clamp(o["gainDb"].number(0), -60.0, 12.0);
        s.pan = std::clamp(o["pan"].number(0), -1.0, 1.0);
        s.tune = std::clamp(o["tune"].number(0), -12.0, 12.0);
        s.decay = std::clamp(o["decay"].number(1), 0.05, 1.0);
        for (const auto& lj : o["layers"].items()) {
            SampleLayer l;
            l.velLo = std::clamp(lj["velLo"].integer(1), 1, 127);
            l.velHi = std::clamp(lj["velHi"].integer(127), l.velLo, 127);
            for (const auto& f : lj["files"].items()) if (f.isString()) l.files.push_back(resolvePath(f.string(), baseDir));
            s.layers.push_back(l);
        }
        std::sort(s.layers.begin(), s.layers.end(), [](const SampleLayer& x, const SampleLayer& y) { return x.velLo < y.velLo; });
    }
    return k;
}

}  // namespace mdm
