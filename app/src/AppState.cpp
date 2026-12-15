#include "AppState.h"

#include "metalidim/Random.h"

using namespace mdm;

namespace {
class SongSnapshot : public juce::UndoableAction {
public:
    SongSnapshot(AppState& s, Song before, Song after, int selBefore, int selAfter)
        : state(s), a(std::move(before)), b(std::move(after)), selA(selBefore), selB(selAfter) {}
    bool perform() override { state.song = b; state.selectedSection = selB; state.dirty = true; state.sendChangeMessage(); return true; }
    bool undo() override { state.song = a; state.selectedSection = selA; state.dirty = true; state.sendChangeMessage(); return true; }
    int getSizeInUnits() override { return static_cast<int>((a.sections.size() + b.sections.size()) * 64 + 1); }

private:
    AppState& state;
    Song a, b;
    int selA, selB;
};
}  // namespace

AppState::AppState() {
    juce::PropertiesFile::Options o;
    o.applicationName = "Metalidim";
    o.filenameSuffix = ".settings";
    o.osxLibrarySubFolder = "Application Support";
    o.folderName = "Metalidim";
    properties.setStorageParameters(o);
    mapsDir().createDirectory();
    presetsDir().createDirectory();

    const auto mapId = properties.getUserSettings()->getValue("mapId", "superior3");
    map = DrumMap::factory("superior3");
    for (const auto& m : availableMaps()) if (juce::String(m.id) == mapId) map = m;
    song.settings.genre = Genre::Death;
    song.settings.bpm = 200;
    song.mapping = map.id;
}

void AppState::changed(bool markDirty) {
    if (markDirty) dirty = true;
    sendChangeMessage();
}

void AppState::perform(const juce::String& name, const std::function<void(Song&)>& fn, int newSelection) {
    Song before = song;
    Song after = song;
    fn(after);
    int selAfter = newSelection >= 0 ? newSelection : selectedSection;
    if (after.sections.empty()) selAfter = 0;
    else selAfter = juce::jlimit(0, static_cast<int>(after.sections.size()) - 1, selAfter);
    undo.beginNewTransaction(name);
    undo.perform(new SongSnapshot(*this, std::move(before), std::move(after), selectedSection, selAfter), name);
}

void AppState::settingsChanged() {
    if (onSettingsEdited) onSettingsEdited();
    changed();
}

void AppState::generateNewSong(double lengthSeconds) {
    perform("Generate Song", [&](Song& s) {
        Song n = Generator::autoArrange(s.settings, lengthSeconds);
        n.title = s.title == "Untitled" ? n.title : s.title;
        n.mapping = s.mapping;
        Generator::generateAll(n);
        s = std::move(n);
    }, 0);
}

void AppState::generateSingleGroove(SectionType type, int bars) {
    perform("Generate Groove", [&](Song& s) {
        Song n = Generator::singlePart(s.settings, type, bars, SectionParams{});
        n.mapping = s.mapping;
        Generator::generateAll(n);
        s = std::move(n);
    }, 0);
}

void AppState::regenerateAll() {
    perform("Regenerate All", [](Song& s) {
        // A fresh take of every unlocked section, keeping the arrangement.
        for (auto& sec : s.sections) if (!sec.locked) sec.seed = hashCombine(sec.seed, 0x52454745ull);
        Generator::generateAll(s);
    });
}

void AppState::regenerateSection(int i) {
    if (i < 0 || i >= static_cast<int>(song.sections.size())) return;
    perform("Regenerate Section", [i](Song& s) { Generator::generateSection(s, static_cast<size_t>(i)); });
}

void AppState::applyVariation(int i, VariationOp op) {
    if (i < 0 || i >= static_cast<int>(song.sections.size())) return;
    perform(juce::String("Variation: ") + variationOpId(op), [i, op](Song& s) { Generator::applyVariation(s, static_cast<size_t>(i), op); });
}

void AppState::selectSection(int i) {
    selectedSection = juce::jlimit(0, juce::jmax(0, static_cast<int>(song.sections.size()) - 1), i);
    sendChangeMessage();
}

bool AppState::isAudible(Articulation a) const {
    bool anySolo = false;
    for (bool s : soloed) anySolo |= s;
    const auto i = static_cast<size_t>(a);
    if (anySolo) return soloed[i];
    return !muted[i];
}

bool AppState::saveProject(const juce::File& f) {
    try {
        const bool custom = !map.isFactory;
        mdm::saveProject(f.getFullPathName().toStdString(), song, custom ? &map : nullptr);
        projectFile = f;
        dirty = false;
        properties.getUserSettings()->setValue("lastProject", f.getFullPathName());
        sendChangeMessage();
        return true;
    } catch (const std::exception& e) {
        lastError = e.what();
        return false;
    }
}

bool AppState::loadProject(const juce::File& f) {
    try {
        DrumMap custom;
        bool hasCustom = false;
        Song s = mdm::loadProject(f.getFullPathName().toStdString(), &custom, &hasCustom);
        song = std::move(s);
        if (hasCustom) map = custom;
        else for (const auto& m : availableMaps()) if (m.id == song.mapping) map = m;
        projectFile = f;
        selectedSection = 0;
        undo.clearUndoHistory();
        dirty = false;
        sendChangeMessage();
        return true;
    } catch (const std::exception& e) {
        lastError = e.what();
        return false;
    }
}

void AppState::newProject() {
    GenerationSettings keep = song.settings;
    song = Song{};
    song.settings = keep;
    song.mapping = map.id;
    projectFile = juce::File();
    selectedSection = 0;
    undo.clearUndoHistory();
    dirty = false;
    sendChangeMessage();
}

juce::File AppState::dataDir() const {
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Metalidim");
}
juce::File AppState::mapsDir() const { return dataDir().getChildFile("Drum Maps"); }
juce::File AppState::presetsDir() const { return dataDir().getChildFile("Presets"); }

std::vector<DrumMap> AppState::availableMaps() const {
    auto maps = DrumMap::factoryMaps();
    for (const auto& f : mapsDir().findChildFiles(juce::File::findFiles, false, "*.mdmap")) {
        try { maps.push_back(loadDrumMap(f.getFullPathName().toStdString())); } catch (...) {}
    }
    return maps;
}

void AppState::setMap(const DrumMap& m) {
    map = m;
    song.mapping = m.id;
    properties.getUserSettings()->setValue("mapId", juce::String(m.id));
    changed();
}

bool AppState::saveUserMap(const DrumMap& m) {
    try {
        auto f = mapsDir().getChildFile(juce::File::createLegalFileName(juce::String(m.id)) + ".mdmap");
        saveDrumMap(f.getFullPathName().toStdString(), m);
        return true;
    } catch (const std::exception& e) {
        lastError = e.what();
        return false;
    }
}

juce::StringArray AppState::presetNames() const {
    juce::StringArray names;
    for (const auto& f : presetsDir().findChildFiles(juce::File::findFiles, false, "*.mdmpreset")) names.add(f.getFileNameWithoutExtension());
    names.sort(true);
    return names;
}

bool AppState::savePreset(const juce::String& name) {
    try {
        auto f = presetsDir().getChildFile(juce::File::createLegalFileName(name) + ".mdmpreset");
        mdm::savePreset(f.getFullPathName().toStdString(), name.toStdString(), song.settings);
        return true;
    } catch (const std::exception& e) {
        lastError = e.what();
        return false;
    }
}

bool AppState::loadPreset(const juce::String& name) {
    try {
        auto f = presetsDir().getChildFile(juce::File::createLegalFileName(name) + ".mdmpreset");
        song.settings = mdm::loadPreset(f.getFullPathName().toStdString());
        changed();
        return true;
    } catch (const std::exception& e) {
        lastError = e.what();
        return false;
    }
}

bool AppState::deletePreset(const juce::String& name) {
    return presetsDir().getChildFile(juce::File::createLegalFileName(name) + ".mdmpreset").deleteFile();
}

double AppState::tickToSeconds(Tick t) const {
    double sec = 0;
    for (size_t i = 0; i < song.sections.size(); ++i) {
        const Tick start = song.sectionStart(i), len = song.sectionLength(i);
        if (t < start + len || i + 1 == song.sections.size()) return sec + ticksToSeconds(t - start, song.bpmOf(i));
        sec += ticksToSeconds(len, song.bpmOf(i));
    }
    return ticksToSeconds(t, song.settings.bpm);
}

Tick AppState::secondsToTick(double s) const {
    double acc = 0;
    for (size_t i = 0; i < song.sections.size(); ++i) {
        const double d = ticksToSeconds(song.sectionLength(i), song.bpmOf(i));
        if (s < acc + d || i + 1 == song.sections.size()) return song.sectionStart(i) + mdm::secondsToTicks(s - acc, song.bpmOf(i));
        acc += d;
    }
    return mdm::secondsToTicks(s, song.settings.bpm);
}
