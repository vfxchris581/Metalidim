#pragma once
// Metalidim Studio main window content: menu bar, transport, Arrange / Mixer / Drum Generator
// pages, the MIDI note editor and plugin windows.
#include <juce_audio_utils/juce_audio_utils.h>

#include "ArrangeView.h"
#include "MixerPanel.h"
#include "PianoRoll.h"
#include "Session.h"

namespace daw {

class MainComponent : public juce::Component, public juce::MenuBarModel, private juce::ChangeListener, private juce::Timer {
public:
    MainComponent(juce::AudioDeviceManager& dm, PluginHost& host);
    ~MainComponent() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress&) override;

    juce::StringArray getMenuBarNames() override;
    juce::PopupMenu getMenuForIndex(int index, const juce::String& name) override;
    void menuItemSelected(int id, int menuIndex) override;

    // Window close: asks to save; calls `done(true)` when it is fine to quit.
    void confirmClose(std::function<void(bool)> done);
    bool openProject(const juce::File& f);
    Session& getSession() { return session; }
    void openClipForTest(int track, int clip) { openClip(track, clip); }
    void showPageForTest(int p) { showPage(p); }

private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    void updateTransport();
    void showPage(int page);
    void chooseInstrument(int track);
    void insertClicked(int track, int slot);
    void trackMenu(int track);
    void openEditor(std::shared_ptr<Device> d);
    void openGenerator(int track);
    void openClip(int track, int clip);
    void showAudioSettings();
    void showPluginManager();
    void saveAs(std::function<void(bool)> after = {});
    void save(std::function<void(bool)> after = {});
    void openDialog();
    void exportMixdown();
    void importFiles(bool midi);
    void message(const juce::String& text);
    void addRecent(const juce::File& f);

    juce::AudioDeviceManager& devices;
    PluginHost& host;
    Session session;
    ArrangeState arrangeState;
    juce::MenuBarComponent menuBar;
    juce::Image background;

    // Transport.
    juce::TextButton homeBtn, playBtn{"Play"}, stopBtn{"Stop"}, recBtn{"Rec"}, loopBtn{"Loop"}, clickBtn{"Click"};
    juce::Label tempoLabel{"t", "BPM"}, positionLabel, cpuLabel, deviceLabel, title{"title", "METALIDIM"};
    juce::Slider tempo;
    juce::ComboBox sigBox;
    juce::TextButton pageBtns[3];
    juce::TextButton audioBtn{"Audio..."};

    ArrangeView arrange;
    MixerPanel mixer;
    PianoRoll pianoRoll;
    juce::Component generatorPage;
    std::unique_ptr<juce::AudioProcessorEditor> generatorEditor;
    juce::Viewport generatorViewport;
    juce::Label generatorHint;
    int generatorTrack = -1;
    int page = 0;
    bool rollOpen = false;
    juce::Label status;
    juce::String statusText;
    double statusUntil = 0;

    struct PluginWindow;
    std::vector<std::unique_ptr<PluginWindow>> windows;
    std::unique_ptr<juce::FileChooser> chooser;
    std::unique_ptr<juce::DialogWindow> dialog;
};

}  // namespace daw
