#pragma once
// Metalidim Studio main window content: menu bar, transport, Arrange / Mixer / Drum Generator
// pages, the MIDI note editor and plugin windows.
#include <juce_audio_utils/juce_audio_utils.h>

#include "ArrangeView.h"
#include "MixerPanel.h"
#include "ChannelStrip.h"
#include "PianoRoll.h"
#include "StudioTools.h"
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
    void popOutForTest(int which);  // 0 mixer, 1 note editor, 2 drum generator, 3 tuner, 4 metronome
    juce::Component* toolWindowContent(int which);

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
    bool handleEditKey(const juce::KeyPress& k);
    void setTool(ArrangeState::Tool t);
    void copySelection(bool cut);
    void pasteAt(double beat);
    void nudge(double beats);
    std::unique_ptr<ChannelStrip> makeStrip(int track);
    void refreshStrips(bool force);
    void popOutMixer();
    void popOutNoteEditor();
    void popOutGenerator();
    void showTuner();
    void showMetronome();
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
    juce::TextButton pageBtns[3];  // Edit (F2), Mix (F3), Drums
    juce::TextButton audioBtn{"Audio..."}, clickSetBtn, tunerBtn{"Tuner"};
    // Studio One style toolbar and transport.
    std::unique_ptr<juce::Button> toolBtns[8];
    juce::TextButton snapBtn{"Snap"}, snapEventsBtn{"Events"}, autoscrollBtn{"Autoscroll"}, precountBtn{"Precount"}, inspectorBtn{"Inspector"};
    juce::TextButton rewindBtn, ffwdBtn;
    juce::ComboBox gridBox;
    bool consoleOpen = false;
    void updateToolbar();
    void toggleEditor();
    void toggleConsole();
    void toggleInspector();
    void addTrackMenu();
    void selectTrack(int t);
    void selectAdjacentEvent(int dir);
    void setGrid(int index);

    ArrangeView arrange;
    MixerPanel mixer;
    PianoRoll pianoRoll;
    juce::Component generatorPage;
    std::unique_ptr<juce::AudioProcessorEditor> generatorEditor;
    juce::Viewport generatorViewport;
    juce::Label generatorHint;
    int generatorTrack = -1;
    juce::TextButton genPopBtn{"Pop out"}, genBackBtn{"Show the drum generator here"};
    bool generatorPopped = false;
    // Channel strips next to the editors (inspector, note editor, drum generator).
    bool showInspector = true;  // F4
    std::unique_ptr<ChannelStrip> inspectorStrip, rollStrip, genStrip;
    int stripTrack = -2;
    size_t stripTrackCount = 0;
    int page = 0;
    bool rollOpen = false;
    juce::Label status;
    juce::String statusText;
    double statusUntil = 0;

    struct PluginWindow;
    struct ToolWindow;
    std::unique_ptr<ToolWindow> mixerWindow, rollWindow, generatorWindow, tunerWindow, metronomeWindow;
    std::vector<std::unique_ptr<PluginWindow>> windows;
    std::unique_ptr<juce::FileChooser> chooser;
    std::unique_ptr<juce::DialogWindow> dialog;
};

}  // namespace daw
