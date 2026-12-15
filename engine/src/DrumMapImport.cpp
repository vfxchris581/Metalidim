#include "metalidim/DrumMapImport.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <regex>
#include <sstream>

#include "metalidim/Project.h"
#include "metalidim/SampleKit.h"

namespace mdm {

namespace {
std::string xmlUnescape(std::string s) {
    const std::pair<const char*, const char*> ents[] = {{"&lt;", "<"}, {"&gt;", ">"}, {"&quot;", "\""}, {"&apos;", "'"}, {"&amp;", "&"}};
    for (const auto& e : ents) {
        size_t p = 0;
        while ((p = s.find(e.first, p)) != std::string::npos) { s.replace(p, std::strlen(e.first), e.second); p += std::strlen(e.second); }
    }
    return s;
}
std::string trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}
std::string attr(const std::string& tag, const std::string& name) {
    std::smatch m;
    std::regex r(name + "\\s*=\\s*\"([^\"]*)\"");
    return std::regex_search(tag, m, r) ? xmlUnescape(m[1].str()) : std::string();
}
// Words that mark sounds outside a metal kit, or alternative versions we never pick.
bool isIgnored(const std::string& lowerName) {
    for (const char* w : {"cowbell", "tamb", "clap", "shaker", "conga", "bongo", "timbale", "agogo", "claves", "triangle",
                          "woodblock", "whistle", "guiro", "cuica", "vibraslap", "cabasa", "maracas", "aux", "fx", "sfx",
                          "metronome", "click", "perc", "gong", "bell tree", "sleigh", "castanet", "cc", "control"})
        if (lowerName.find(w) != std::string::npos) return true;
    return false;
}
}  // namespace

std::vector<NamedNote> parseNoteNames(const std::string& text, const std::string& fileName) {
    std::vector<NamedNote> out;
    // Cubase / Nuendo drum map (.drm): <item> … <int name="INote" value="36"/> <int name="ONote" …/> <string name="Name" value="Kick"/>
    if (text.find("<DrumMap") != std::string::npos || text.find("name=\"INote\"") != std::string::npos) {
        std::regex item("<item>([\\s\\S]*?)</item>");
        for (auto it = std::sregex_iterator(text.begin(), text.end(), item); it != std::sregex_iterator(); ++it) {
            const std::string body = (*it)[1].str();
            auto intField = [&](const char* n) {
                std::smatch m;
                std::regex r(std::string("<int\\s+name=\"") + n + "\"\\s+value=\"(-?\\d+)\"");
                return std::regex_search(body, m, r) ? std::stoi(m[1].str()) : -1;
            };
            std::smatch nm;
            std::regex nr("<string\\s+name=\"Name\"\\s+value=\"([^\"]*)\"");
            if (!std::regex_search(body, nm, nr)) continue;
            int note = intField("ONote");  // the note the instrument actually receives
            if (note < 0) note = intField("Pitch");
            if (note < 0) note = intField("INote");
            const std::string name = trim(xmlUnescape(nm[1].str()));
            if (note >= 0 && note <= 127 && !name.empty()) out.push_back({note, name});
        }
        if (!out.empty()) return out;
    }
    // Studio One pitch list: <Music.PitchName pitch="36" name="Kick"/>
    if (text.find("PitchName") != std::string::npos) {
        std::regex tag("<Music\\.PitchName\\b[^>]*>");
        for (auto it = std::sregex_iterator(text.begin(), text.end(), tag); it != std::sregex_iterator(); ++it) {
            const std::string t = (*it)[0].str();
            const std::string p = attr(t, "pitch"), n = trim(attr(t, "name"));
            if (!p.empty() && !n.empty()) {
                const int note = std::stoi(p);
                if (note >= 0 && note <= 127) out.push_back({note, n});
            }
        }
        if (!out.empty()) return out;
    }
    // Reaper note names ("36 Kick"), CSV ("36,Kick" / "Kick;36"), tab separated.
    std::istringstream in(text);
    std::string line;
    std::regex numFirst("^\\s*(\\d{1,3})\\s*[,;\\t: ]\\s*\"?([^\"]+?)\"?\\s*$");
    std::regex nameFirst("^\\s*\"?([^\",;\\t]+?)\"?\\s*[,;\\t]\\s*(\\d{1,3})\\s*$");
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const std::string t = trim(line);
        if (t.empty() || t[0] == '#' || t[0] == '/') continue;
        std::smatch m;
        if (std::regex_match(t, m, numFirst)) {
            const int note = std::stoi(m[1].str());
            if (note <= 127) out.push_back({note, trim(m[2].str())});
        } else if (std::regex_match(t, m, nameFirst)) {
            const int note = std::stoi(m[2].str());
            if (note <= 127) out.push_back({note, trim(m[1].str())});
        }
    }
    if (out.empty()) throw JsonError("no note names found in " + (fileName.empty() ? std::string("the file") : fileName));
    return out;
}

ImportedMap drumMapFromNames(const std::vector<NamedNote>& notes, const std::string& mapName) {
    ImportedMap r;
    r.map.id = "imported";
    r.map.name = mapName;
    r.map.vendor = "My Maps";
    r.map.source = "Imported from a drum map file";
    r.map.description = "Built from the note names of an imported drum map. Press Test on each drum to confirm.";
    for (auto& e : r.map.entries) e = MapEntry{};
    // Lower score = better candidate (simpler name, the second open-hat stage, the lowest note).
    std::array<int, kArticulationCount> best{};
    best.fill(1 << 30);
    for (const auto& nn : notes) {
        std::string lower = nn.name;
        for (auto& c : lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (isIgnored(lower)) { r.ignored.push_back(std::to_string(nn.note) + " " + nn.name); continue; }
        auto g = guessSample(nn.name);
        if (!g) { r.ignored.push_back(std::to_string(nn.note) + " " + nn.name); continue; }
        Articulation a = g->art;
        // Words that mean a different stroke than the plain hit: keep them out of the main slots.
        const bool variant = lower.find("flam") != std::string::npos || lower.find("roll") != std::string::npos ||
                             lower.find("ruff") != std::string::npos || lower.find("drag") != std::string::npos ||
                             lower.find("buzz") != std::string::npos || lower.find("swirl") != std::string::npos ||
                             lower.find("left") != std::string::npos || lower.find("sub") != std::string::npos ||
                             lower.find("muted") != std::string::npos || lower.find("off") != std::string::npos;
        int words = 1;
        for (size_t i = 1; i < lower.size(); ++i) if (std::isspace(static_cast<unsigned char>(lower[i])) && !std::isspace(static_cast<unsigned char>(lower[i - 1]))) ++words;
        int score = words * 100 + (variant ? 5000 : 0) + nn.note / 10;
        if (a == Articulation::HiHatOpen) {
            // Prefer the second opening ("Open 2"), a medium open hat that reads as "open" in metal.
            int level = -1;
            for (size_t i = 0; i < lower.size(); ++i) if (std::isdigit(static_cast<unsigned char>(lower[i]))) { level = lower[i] - '0'; break; }
            score = 100 + (level < 0 ? 50 : std::abs(level - 2) * 60) + (lower.find("tip") != std::string::npos ? 10 : 0);
        }
        if (a == Articulation::RideBow && lower.find("tip") != std::string::npos) score -= 50;  // bow tip is the classic ride sound
        if ((a == Articulation::HiHatClosed || a == Articulation::HiHatTight) && lower.find("tip") != std::string::npos) score -= 50;
        const auto idx = static_cast<size_t>(a);
        if (score < best[idx]) {
            best[idx] = score;
            r.map.entries[idx] = MapEntry{nn.note, false, nn.name};
        }
    }
    for (int i = 0; i < kArticulationCount; ++i) {
        const auto& e = r.map.entries[static_cast<size_t>(i)];
        if (e.note >= 0) r.used.push_back(std::to_string(e.note) + " " + e.label + " -> " + articulationName(static_cast<Articulation>(i)));
    }
    if (r.map.entries[static_cast<size_t>(Articulation::Kick)].note < 0 || r.map.entries[static_cast<size_t>(Articulation::SnareCenter)].note < 0)
        throw JsonError("could not find a kick and a snare among the note names");
    return r;
}

ImportedMap importDrumMapFile(const std::string& path) {
    const std::string text = loadTextFile(path);
    std::string name = path;
    auto slash = name.find_last_of("/\\");
    if (slash != std::string::npos) name = name.substr(slash + 1);
    auto dot = name.find_last_of('.');
    if (dot != std::string::npos) name = name.substr(0, dot);
    // Cubase/S1 files carry their own title.
    std::smatch m;
    if (std::regex_search(text, m, std::regex("<DrumMap>\\s*<string\\s+name=\"Name\"\\s+value=\"([^\"]+)\""))) name = xmlUnescape(m[1].str());
    else if (std::regex_search(text, m, std::regex("PitchNameList[^>]*title=\"([^\"]+)\""))) name = xmlUnescape(m[1].str());
    return drumMapFromNames(parseNoteNames(text, path), name);
}

}  // namespace mdm
