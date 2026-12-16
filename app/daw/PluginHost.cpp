#include "PluginHost.h"

#include "BuiltinInstruments.h"

#include <map>

namespace daw {

namespace {
// Scans each plug-in in a separate process (this executable with --scan-plugin), so a plug-in
// that crashes or hangs while loading (unlicensed or broken plug-ins often do) cannot take the
// application down. Such plug-ins end up in the Plugin Manager's failed list.
class OutOfProcessScanner : public juce::KnownPluginList::CustomScanner {
public:
    bool findPluginTypesFor(juce::AudioPluginFormat& format, juce::OwnedArray<juce::PluginDescription>& result, const juce::String& id) override {
        const auto exe = juce::File::getSpecialLocation(juce::File::currentExecutableFile);
        const auto out = juce::File::createTempFile(".xml");
        juce::ChildProcess child;
        if (!child.start(juce::StringArray{exe.getFullPathName(), "--scan-plugin", format.getName(), id, out.getFullPathName()}, 0)) return false;
        const auto deadline = juce::Time::getMillisecondCounter() + 90000;  // a plug-in that hangs for 90 s is treated as failed
        while (child.isRunning()) {
            if (shouldExit() || juce::Time::getMillisecondCounter() > deadline) { child.kill(); out.deleteFile(); return false; }
            child.waitForProcessToFinish(100);
        }
        const bool ok = child.getExitCode() == 0;
        if (ok) {
            if (auto xml = juce::parseXML(out))
                for (auto* e : xml->getChildIterator()) {
                    auto d = std::make_unique<juce::PluginDescription>();
                    if (d->loadFromXml(*e)) result.add(d.release());
                }
        }
        out.deleteFile();
        return ok;
    }
};
}  // namespace

int runPluginScanChild(const juce::StringArray& args) {
    // Metalidim --scan-plugin <format> <file or identifier> <output.xml>
    const int at = args.indexOf("--scan-plugin");
    if (at < 0 || at + 3 >= args.size()) return 2;
    juce::AudioPluginFormatManager fm;
    fm.addDefaultFormats();
    for (int i = 0; i < fm.getNumFormats(); ++i) {
        auto* f = fm.getFormat(i);
        if (f->getName() != args[at + 1].unquoted()) continue;
        juce::OwnedArray<juce::PluginDescription> found;
        f->findAllTypesForFile(found, args[at + 2].unquoted());
        juce::XmlElement root("PLUGINS");
        for (auto* d : found) root.addChildElement(d->createXml().release());
        return root.writeTo(juce::File(args[at + 3].unquoted())) ? 0 : 3;
    }
    return 4;
}

PluginHost::PluginHost() {
    formats.addDefaultFormats();
    juce::PropertiesFile::Options o;
    o.applicationName = "Metalidim";
    o.filenameSuffix = ".settings";
    o.osxLibrarySubFolder = "Application Support";
    settings = std::make_unique<juce::PropertiesFile>(settingsDir().getChildFile("Metalidim.settings"), o);
    loadList();
    known.addChangeListener(this);
    known.setCustomScanner(std::make_unique<OutOfProcessScanner>());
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
        known.scanAndAddFile(f.getFullPathName(), false, found, *fmt);
        if (!found.isEmpty()) { saveList(); return true; }
        known.addToBlacklist(f.getFullPathName());  // crashed or contained nothing: skip it in future scans
        saveList();
        error = f.getFileName() + " could not be loaded (it crashed, hung or is not a working VST3 plug-in)";
        return false;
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
