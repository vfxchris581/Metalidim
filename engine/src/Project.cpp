#include "metalidim/Project.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace mdm {

namespace {
double num(const Json& j, const char* k, double def) { return j[k].isNumber() ? j[k].number() : def; }
bool flag(const Json& j, const char* k, bool def) { return j[k].isBool() ? j[k].boolean() : def; }
double unit(const Json& j, const char* k, double def) { return std::clamp(num(j, k, def), 0.0, 1.0); }

std::string u64str(uint64_t v) { return std::to_string(v); }
uint64_t strU64(const Json& j, uint64_t def) {
    if (j.isString()) { try { return std::stoull(j.string()); } catch (...) { return def; } }
    if (j.isNumber()) return static_cast<uint64_t>(j.number());
    return def;
}
}  // namespace

Json controlsToJson(const PerformanceControls& c) {
    Json j = Json::object();
    j["intensity"] = c.intensity;
    j["grooveComplexity"] = c.grooveComplexity;
    j["technicalDifficulty"] = c.technicalDifficulty;
    j["doubleBass"] = c.doubleBass;
    j["blast"] = c.blast;
    j["snareComplexity"] = c.snareComplexity;
    j["cymbalActivity"] = c.cymbalActivity;
    j["tomActivity"] = c.tomActivity;
    j["fillFrequency"] = c.fillFrequency;
    j["fillLength"] = c.fillLength;
    j["fillIntensity"] = c.fillIntensity;
    j["fillComplexity"] = c.fillComplexity;
    return j;
}

PerformanceControls controlsFromJson(const Json& j, const PerformanceControls& d) {
    PerformanceControls c;
    c.intensity = unit(j, "intensity", d.intensity);
    c.grooveComplexity = unit(j, "grooveComplexity", d.grooveComplexity);
    c.technicalDifficulty = unit(j, "technicalDifficulty", d.technicalDifficulty);
    c.doubleBass = unit(j, "doubleBass", d.doubleBass);
    c.blast = unit(j, "blast", d.blast);
    c.snareComplexity = unit(j, "snareComplexity", d.snareComplexity);
    c.cymbalActivity = unit(j, "cymbalActivity", d.cymbalActivity);
    c.tomActivity = unit(j, "tomActivity", d.tomActivity);
    c.fillFrequency = unit(j, "fillFrequency", d.fillFrequency);
    c.fillLength = unit(j, "fillLength", d.fillLength);
    c.fillIntensity = unit(j, "fillIntensity", d.fillIntensity);
    c.fillComplexity = unit(j, "fillComplexity", d.fillComplexity);
    return c;
}

Json settingsToJson(const GenerationSettings& s) {
    Json j = Json::object();
    j["genre"] = genreId(s.genre);
    j["bpm"] = s.bpm;
    j["timeSignature"] = Json(Json::Array{Json(s.timeSig.num), Json(s.timeSig.den)});
    j["skill"] = static_cast<int>(s.skill);
    Json kit = Json::object();
    kit["rackToms"] = s.kit.rackToms;
    kit["floorToms"] = s.kit.floorToms;
    kit["doublePedal"] = s.kit.doublePedal;
    kit["china"] = s.kit.hasChina;
    kit["splash"] = s.kit.hasSplash;
    kit["stack"] = s.kit.hasStack;
    kit["secondCrash"] = s.kit.hasSecondCrash;
    kit["hiHatClutch"] = s.kit.hiHatClutch;
    j["kit"] = kit;
    j["controls"] = controlsToJson(s.controls);
    Json h = Json::object();
    h["amount"] = s.humanize.amount;
    h["tightness"] = s.humanize.tightness;
    h["velocityVariation"] = s.humanize.velocityVariation;
    h["timingVariation"] = s.humanize.timingVariation;
    h["ghostNotes"] = s.humanize.ghostNotes;
    h["flams"] = s.humanize.flams;
    j["humanize"] = h;
    j["leadRightFoot"] = s.leadRightFoot;
    j["seed"] = u64str(s.seed);
    return j;
}

GenerationSettings settingsFromJson(const Json& j) {
    GenerationSettings s;
    Genre g;
    if (genreFromId(j["genre"].string(), g)) s.genre = g;
    s.bpm = std::clamp(num(j, "bpm", s.bpm), 20.0, 400.0);
    const auto& ts = j["timeSignature"].items();
    if (ts.size() == 2) {
        int n = ts[0].integer(4), d = ts[1].integer(4);
        if (n >= 1 && n <= 32 && (d == 2 || d == 4 || d == 8 || d == 16)) s.timeSig = {n, d};
    }
    s.skill = static_cast<SkillLevel>(std::clamp(j["skill"].integer(static_cast<int>(s.skill)), 0, 3));
    const Json& k = j["kit"];
    s.kit.rackToms = std::clamp(k["rackToms"].integer(s.kit.rackToms), 1, 3);
    s.kit.floorToms = std::clamp(k["floorToms"].integer(s.kit.floorToms), 0, 2);
    s.kit.doublePedal = flag(k, "doublePedal", s.kit.doublePedal);
    s.kit.hasChina = flag(k, "china", s.kit.hasChina);
    s.kit.hasSplash = flag(k, "splash", s.kit.hasSplash);
    s.kit.hasStack = flag(k, "stack", s.kit.hasStack);
    s.kit.hasSecondCrash = flag(k, "secondCrash", s.kit.hasSecondCrash);
    s.kit.hiHatClutch = flag(k, "hiHatClutch", s.kit.hiHatClutch);
    s.controls = controlsFromJson(j["controls"], s.controls);
    const Json& h = j["humanize"];
    s.humanize.amount = unit(h, "amount", s.humanize.amount);
    s.humanize.tightness = unit(h, "tightness", s.humanize.tightness);
    s.humanize.velocityVariation = unit(h, "velocityVariation", s.humanize.velocityVariation);
    s.humanize.timingVariation = unit(h, "timingVariation", s.humanize.timingVariation);
    s.humanize.ghostNotes = flag(h, "ghostNotes", s.humanize.ghostNotes);
    s.humanize.flams = flag(h, "flams", s.humanize.flams);
    s.leadRightFoot = flag(j, "leadRightFoot", s.leadRightFoot);
    s.seed = strU64(j["seed"], s.seed);
    return s;
}

Json songToJson(const Song& song, const DrumMap* customMap) {
    Json j = Json::object();
    j["format"] = "metalidim-project";
    j["version"] = kProjectVersion;
    j["title"] = song.title;
    j["mapping"] = song.mapping;
    if (customMap) j["customMap"] = customMap->toJson();
    j["settings"] = settingsToJson(song.settings);
    j["nextSectionId"] = u64str(song.nextSectionId);
    Json secs = Json::array();
    for (const auto& s : song.sections) {
        Json o = Json::object();
        o["id"] = u64str(s.id);
        o["type"] = sectionTypeId(s.type);
        if (!s.name.empty()) o["name"] = s.name;
        o["bars"] = s.bars;
        o["seed"] = u64str(s.seed);
        if (s.hasBpm) o["bpm"] = s.bpm;
        if (s.hasTimeSig) o["timeSignature"] = Json(Json::Array{Json(s.timeSig.num), Json(s.timeSig.den)});
        o["locked"] = s.locked;
        o["humanizeSalt"] = u64str(s.humanizeSalt);
        o["humanizeBoost"] = s.humanizeBoost;
        Json p = Json::object();
        p["groove"] = grooveStyleId(s.params.groove);
        p["blast"] = blastStyleId(s.params.blast);
        p["kick"] = kickPatternId(s.params.kick);
        p["cymbal"] = cymbalVoiceId(s.params.cymbal);
        p["fill"] = fillStyleId(s.params.fill);
        p["cymbalRate"] = s.params.cymbalRate;
        p["fillAtEnd"] = s.params.fillAtEnd;
        p["fillPulses"] = s.params.fillPulses;
        p["crashOnEntry"] = s.params.crashOnEntry;
        if (s.params.hasControls) p["controls"] = controlsToJson(s.params.controls);
        o["params"] = p;
        o["generated"] = s.generated;
        o["summary"] = s.summary;
        // Hits: [gridTick, tick, articulation, velocity, baseVelocity, limb, flags, length]
        Json hits = Json::array();
        for (const auto& h : s.hits) {
            hits.push(Json(Json::Array{Json(static_cast<long long>(h.gridTick)), Json(static_cast<long long>(h.tick)),
                                       Json(articulationId(h.art)), Json(static_cast<int>(h.velocity)),
                                       Json(static_cast<int>(h.baseVelocity)), Json(static_cast<int>(h.limb)),
                                       Json(static_cast<int>(h.flags)), Json(h.length)}));
        }
        o["hits"] = hits;
        secs.push(o);
    }
    j["sections"] = secs;
    return j;
}

Song songFromJson(const Json& j, DrumMap* customMapOut, bool* hasCustomMap) {
    if (!j.isObject() || j["format"].string() != "metalidim-project") throw JsonError("not a Metalidim project file");
    if (j["version"].integer(0) > kProjectVersion) throw JsonError("project was saved by a newer version of Metalidim");
    Song song;
    song.title = j["title"].string("Untitled");
    song.mapping = j["mapping"].string("superior3");
    if (hasCustomMap) *hasCustomMap = false;
    if (j.has("customMap") && customMapOut) {
        *customMapOut = DrumMap::fromJson(j["customMap"]);
        if (hasCustomMap) *hasCustomMap = true;
    }
    song.settings = settingsFromJson(j["settings"]);
    song.nextSectionId = strU64(j["nextSectionId"], 1);
    for (const auto& o : j["sections"].items()) {
        Section s;
        s.id = strU64(o["id"], song.nextSectionId);
        song.nextSectionId = std::max(song.nextSectionId, s.id + 1);
        if (!sectionTypeFromId(o["type"].string(), s.type)) throw JsonError("unknown section type: " + o["type"].string());
        s.name = o["name"].string("");
        s.bars = std::clamp(o["bars"].integer(8), 1, 1024);
        s.seed = strU64(o["seed"], 1);
        if (o.has("bpm")) { s.hasBpm = true; s.bpm = std::clamp(o["bpm"].number(120), 20.0, 400.0); }
        const auto& ts = o["timeSignature"].items();
        if (ts.size() == 2) { s.hasTimeSig = true; s.timeSig = {std::clamp(ts[0].integer(4), 1, 32), ts[1].integer(4)}; }
        s.locked = flag(o, "locked", false);
        s.humanizeSalt = strU64(o["humanizeSalt"], 0);
        s.humanizeBoost = unit(o, "humanizeBoost", 0);
        const Json& p = o["params"];
        grooveStyleFromId(p["groove"].string("auto"), s.params.groove);
        blastStyleFromId(p["blast"].string("auto"), s.params.blast);
        kickPatternFromId(p["kick"].string("auto"), s.params.kick);
        cymbalVoiceFromId(p["cymbal"].string("auto"), s.params.cymbal);
        fillStyleFromId(p["fill"].string("auto"), s.params.fill);
        s.params.cymbalRate = std::clamp(p["cymbalRate"].integer(0), 0, 4);
        s.params.fillAtEnd = flag(p, "fillAtEnd", true);
        s.params.fillPulses = std::clamp(p["fillPulses"].integer(0), 0, 32);
        s.params.crashOnEntry = flag(p, "crashOnEntry", true);
        if (p.has("controls")) { s.params.hasControls = true; s.params.controls = controlsFromJson(p["controls"], song.settings.controls); }
        s.generated = flag(o, "generated", false);
        s.summary = o["summary"].string("");
        for (const auto& hj : o["hits"].items()) {
            const auto& a = hj.items();
            if (a.size() < 8) throw JsonError("malformed hit in section " + std::to_string(s.id));
            Hit h;
            h.gridTick = static_cast<Tick>(a[0].number());
            h.tick = static_cast<Tick>(a[1].number());
            if (!articulationFromId(a[2].string(), h.art)) continue;
            h.velocity = static_cast<uint8_t>(std::clamp(a[3].integer(100), 1, 127));
            h.baseVelocity = static_cast<uint8_t>(std::clamp(a[4].integer(100), 1, 127));
            h.limb = static_cast<Limb>(std::clamp(a[5].integer(4), 0, 4));
            h.flags = static_cast<uint16_t>(a[6].integer(0));
            h.length = std::max(1, a[7].integer(120));
            s.hits.push_back(h);
        }
        song.sections.push_back(std::move(s));
    }
    return song;
}

void saveTextFile(const std::string& path, const std::string& text) {
    // Write to a temporary file first so a failed save never destroys the previous file.
    const std::string tmp = path + ".tmp";
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        if (!f) throw std::runtime_error("cannot write " + path);
        f << text;
        if (!f) throw std::runtime_error("error writing " + path);
    }
    std::remove(path.c_str());
    if (std::rename(tmp.c_str(), path.c_str()) != 0) throw std::runtime_error("cannot replace " + path);
}

std::string loadTextFile(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) throw std::runtime_error("cannot open " + path);
    std::ostringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

void saveProject(const std::string& path, const Song& song, const DrumMap* customMap) {
    saveTextFile(path, songToJson(song, customMap).dump(1));
}

Song loadProject(const std::string& path, DrumMap* customMapOut, bool* hasCustomMap) {
    return songFromJson(Json::parse(loadTextFile(path)), customMapOut, hasCustomMap);
}

void savePreset(const std::string& path, const std::string& name, const GenerationSettings& s) {
    Json j = Json::object();
    j["format"] = "metalidim-preset";
    j["version"] = 1;
    j["name"] = name;
    j["settings"] = settingsToJson(s);
    saveTextFile(path, j.dump(2));
}

GenerationSettings loadPreset(const std::string& path, std::string* nameOut) {
    Json j = Json::parse(loadTextFile(path));
    if (j["format"].string() != "metalidim-preset") throw JsonError("not a Metalidim preset file");
    if (nameOut) *nameOut = j["name"].string("Preset");
    return settingsFromJson(j["settings"]);
}

void saveDrumMap(const std::string& path, const DrumMap& map) { saveTextFile(path, map.toJson().dump(2)); }
DrumMap loadDrumMap(const std::string& path) { return DrumMap::fromJson(Json::parse(loadTextFile(path))); }

}  // namespace mdm
