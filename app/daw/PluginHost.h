#pragma once
// VST3 plugin hosting: format manager, the scanned plugin list (saved in the user's settings
// folder), instantiation with a stereo bus layout, and menus for choosing devices.
#include <juce_audio_processors/juce_audio_processors.h>

#include <memory>

#include "DawTypes.h"

namespace daw {

class PluginHost : private juce::ChangeListener {
public:
    PluginHost();
    ~PluginHost() override;
    std::unique_ptr<juce::PropertiesFile> settings;  // app settings (scan paths, audio device, recent projects)
    juce::AudioPluginFormatManager formats;
    juce::KnownPluginList known;

    static juce::File settingsDir();   // ~/Library/Application Support/Metalidim, %APPDATA%\Metalidim, ~/.config/Metalidim
    void loadList();
    void saveList();

    // Scans one plugin file (bundle/folder) and adds what it finds to the list.
    bool scanFile(const juce::File& f, juce::String& error);

    // Creates a device. `builtinId` wins when non-empty. Plugins get a stereo main layout when
    // they accept one; other buses are disabled.
    std::shared_ptr<Device> create(const juce::String& builtinId, const juce::PluginDescription& desc, double sampleRate, int blockSize,
                                   juce::String& error);

    // Menu: built-in instruments (ids 1..), plugins (ids 1000..). `instruments` filters by type.
    void fillMenu(juce::PopupMenu& m, bool instruments) const;
    bool resolveMenuResult(int id, bool instruments, juce::String& builtinId, juce::PluginDescription& desc) const;

    std::unique_ptr<juce::Component> createScanner();
    juce::FileSearchPath defaultSearchPath() const;

private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override { saveList(); }
    std::vector<juce::PluginDescription> sorted(bool instruments) const;
};

}  // namespace daw
