// Metalidim: the desktop application (metal drum generator + studio).
//
//   Metalidim [project.mdaw]          normal start, optionally opening a project
//   Metalidim --self-test [plugin]    headless engine, hosting and UI tests (CI); exit code 0 = pass
//   Metalidim --scan-plugin FORMAT ID OUT.xml   internal: scans one plug-in in a separate process
#include <juce_audio_utils/juce_audio_utils.h>

#include "../src/Theme.h"
#include "MainComponent.h"

int runSelfTest(const juce::StringArray& args);
namespace daw { int runPluginScanChild(const juce::StringArray& args); }

namespace {

class MainWindow : public juce::DocumentWindow {
public:
    MainWindow(juce::AudioDeviceManager& dm, daw::PluginHost& host)
        : DocumentWindow("Metalidim", theme::bg, DocumentWindow::allButtons) {
        setUsingNativeTitleBar(true);
        main = new daw::MainComponent(dm, host);
        setContentOwned(main, true);
        setResizable(true, false);
        setResizeLimits(1100, 680, 10000, 10000);
        int w = 1600, h = 940;
        if (const auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) {
            w = std::max(1100, std::min(w, d->userArea.getWidth() - 40));
            h = std::max(680, std::min(h, d->userArea.getHeight() - 40));
            centreWithSize(w, h);
        } else {
            setBounds(40, 40, w, h);  // no display information (e.g. a virtual X server)
        }
        setVisible(true);
    }
    void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
    daw::MainComponent* main = nullptr;
};

class MetalidimApplication : public juce::JUCEApplication {
public:
    const juce::String getApplicationName() override { return "Metalidim"; }
    const juce::String getApplicationVersion() override { return METALIDIM_VERSION; }
    bool moreThanOneInstanceAllowed() override { return true; }  // the plug-in scanner runs a second copy

    void initialise(const juce::String& commandLine) override {
        const auto args = juce::StringArray::fromTokens(commandLine, true);
        if (args.contains("--scan-plugin")) {  // child process of the out-of-process plug-in scanner
            setApplicationReturnValue(daw::runPluginScanChild(args));
            quit();
            return;
        }
        if (args.contains("--self-test")) {
            setApplicationReturnValue(runSelfTest(args));
            quit();
            return;
        }
        lnf = std::make_unique<theme::LookAndFeel>();
        juce::LookAndFeel::setDefaultLookAndFeel(lnf.get());
        host = std::make_unique<daw::PluginHost>();
        juce::RuntimePermissions::request(juce::RuntimePermissions::recordAudio, [this, args](bool granted) { start(args, granted); });
    }

    void start(const juce::StringArray& args, bool inputsAllowed) {
        auto saved = juce::parseXML(host->settings->getValue("audioDevice"));
        const auto err = devices.initialise(inputsAllowed ? 2 : 0, 2, saved.get(), true);
        if (!saved) {
            for (const auto& in : juce::MidiInput::getAvailableDevices()) devices.setMidiInputDeviceEnabled(in.identifier, true);
        }
        window = std::make_unique<MainWindow>(devices, *host);
        const auto midiOut = host->settings->getValue("midiOut");
        if (midiOut.isNotEmpty()) window->main->getSession().setMidiOutput(midiOut);
        if (err.isNotEmpty()) juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Audio device", err);
        for (const auto& a : args) {
            const juce::File f(a.unquoted());
            if (f.hasFileExtension("mdaw") && f.existsAsFile()) { window->main->openProject(f); break; }
        }
    }

    void shutdown() override {
        if (host) {
            if (auto xml = devices.createStateXml()) host->settings->setValue("audioDevice", xml.get());
            host->settings->saveIfNeeded();
        }
        window.reset();
        devices.closeAudioDevice();
        host.reset();
        juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
        lnf.reset();
    }

    void systemRequestedQuit() override {
        if (!window) { quit(); return; }
        window->main->confirmClose([](bool ok) { if (ok) juce::JUCEApplication::getInstance()->quit(); });
    }

    void anotherInstanceStarted(const juce::String& commandLine) override {
        if (!window) return;
        const juce::File f(commandLine.unquoted().trim());
        if (f.hasFileExtension("mdaw") && f.existsAsFile())
            window->main->confirmClose([this, f](bool ok) { if (ok) window->main->openProject(f); });
    }

private:
    std::unique_ptr<theme::LookAndFeel> lnf;
    std::unique_ptr<daw::PluginHost> host;
    juce::AudioDeviceManager devices;
    std::unique_ptr<MainWindow> window;
};

}  // namespace

START_JUCE_APPLICATION(MetalidimApplication)
