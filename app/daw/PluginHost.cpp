#include "PluginHost.h"

#include "BuiltinInstruments.h"

#include <map>

namespace daw {

PluginHost::PluginHost() {
    formats.addDefaultFormats();
    juce::PropertiesFile::Options o;
    o.applicationName = "Metalidim";
    o.filenameSuffix = ".settings";
    o.osxLibrarySubFolder = "Application Support";
    settings = std::make_unique<juce::PropertiesFile>(settingsDir().getChildFile("Metalidim.settings"), o);
    loadList();
    known.addChangeListener(this);
}

PluginHost::~PluginHost() { known.removeChangeListener(this); }

juce::File PluginHost::settingsDir() {
    auto d = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
#if JUCE_MAC
    d = d.getChildFile("Application Support");
#endif
    d = d.getChildFile("Metalidim");
    d.createDirectory();
    return d;
}

void PluginHost::loadList() {
    if (auto xml = juce::parseXML(settingsDir().getChildFile("plugins.xml"))) known.recreateFromXml(*xml);
}

void PluginHost::saveList() {
    if (auto xml = known.createXml()) xml->writeTo(settingsDir().getChildFile("plugins.xml"));
}

juce::FileSearchPath PluginHost::defaultSearchPath() const {
    for (int i = 0; i < formats.getNumFormats(); ++i)
        if (formats.getFormat(i)->getName() == "VST3") return formats.getFormat(i)->getDefaultLocationsToSearch();
    return {};
}

bool PluginHost::scanFile(const juce::File& f, juce::String& error) {
    for (int i = 0; i < formats.getNumFormats(); ++i) {
        auto* fmt = formats.getFormat(i);
        if (!fmt->fileMightContainThisPluginType(f.getFullPathName())) continue;
        juce::OwnedArray<juce::PluginDescription> found;
        known.scanAndAddFile(f.getFullPathName(), true, found, *fmt);
        if (!found.isEmpty()) { saveList(); return true; }
    }
    error = "No VST3 plugin found in " + f.getFullPathName();
    return false;
}

std::shared_ptr<Device> PluginHost::create(const juce::String& builtinId, const juce::PluginDescription& desc, double sr, int block,
                                           juce::String& error) {
    auto d = std::make_shared<Device>();
    if (builtinId.isNotEmpty()) {
        auto p = createBuiltin(builtinId);
        if (!p) { error = "Unknown built-in device " + builtinId; return nullptr; }
        d->builtinId = builtinId;
        d->name = builtinName(builtinId);
        d->processor = std::move(p);
        return d;
    }
    auto inst = formats.createPluginInstance(desc, sr, block, error);
    if (!inst) {
        if (error.isEmpty()) error = "Could not load " + desc.name;
        return nullptr;
    }
    // Stereo main buses; disable extras (multi-outs, side-chains) so tracks stay stereo.
    inst->disableNonMainBuses();
    auto layout = inst->getBusesLayout();
    if (layout.outputBuses.size() > 0) layout.outputBuses.getReference(0) = juce::AudioChannelSet::stereo();
    if (layout.inputBuses.size() > 0) layout.inputBuses.getReference(0) = juce::AudioChannelSet::stereo();
    if (inst->checkBusesLayoutSupported(layout)) inst->setBusesLayout(layout);
    d->name = desc.name;
    d->desc = desc;
    d->processor = std::shared_ptr<juce::AudioProcessor>(inst.release());
    return d;
}

std::vector<juce::PluginDescription> PluginHost::sorted(bool instruments) const {
    std::vector<juce::PluginDescription> v;
    for (const auto& t : known.getTypes()) if (t.isInstrument == instruments) v.push_back(t);
    std::sort(v.begin(), v.end(), [](const auto& a, const auto& b) {
        return a.manufacturerName.compareIgnoreCase(b.manufacturerName) < 0 ||
               (a.manufacturerName.equalsIgnoreCase(b.manufacturerName) && a.name.compareIgnoreCase(b.name) < 0);
    });
    return v;
}

void PluginHost::fillMenu(juce::PopupMenu& m, bool instruments) const {
    if (instruments) {
        m.addSectionHeader("Built-in");
        const auto ids = builtinInstrumentIds();
        for (int i = 0; i < ids.size(); ++i) m.addItem(1 + i, builtinName(ids[i]));
    }
    const auto list = sorted(instruments);
    m.addSectionHeader(instruments ? "VST3 instruments" : "VST3 effects");
    if (list.empty()) m.addItem(999, "None found: use Options > Plugin Manager to scan", false);
    std::map<juce::String, juce::PopupMenu> byMaker;
    for (size_t i = 0; i < list.size(); ++i) byMaker[list[i].manufacturerName.isEmpty() ? "Unknown" : list[i].manufacturerName].addItem(1000 + static_cast<int>(i), list[i].name);
    for (auto& [maker, sub] : byMaker) m.addSubMenu(maker, sub);
}

bool PluginHost::resolveMenuResult(int id, bool instruments, juce::String& builtinId, juce::PluginDescription& desc) const {
    if (instruments && id >= 1 && id <= builtinInstrumentIds().size()) { builtinId = builtinInstrumentIds()[id - 1]; return true; }
    const auto list = sorted(instruments);
    if (id >= 1000 && id - 1000 < static_cast<int>(list.size())) { desc = list[static_cast<size_t>(id - 1000)]; return true; }
    return false;
}

std::unique_ptr<juce::Component> PluginHost::createScanner() {
    auto dead = settingsDir().getChildFile("scan-crash.txt");  // plugins that crash the scan are skipped next time
    return std::make_unique<juce::PluginListComponent>(formats, known, dead, settings.get(), true);
}

}  // namespace daw
