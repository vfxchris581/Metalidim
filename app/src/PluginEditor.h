#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

#include "ControlPanel.h"
#include "DrumGrid.h"
#include "ExportBar.h"
#include "MixerView.h"
#include "PluginProcessor.h"
#include "SectionInspector.h"
#include "Theme.h"
#include "Timeline.h"

class MetalidimEditor : public juce::AudioProcessorEditor, private juce::Timer, private juce::ChangeListener {
public:
    explicit MetalidimEditor(MetalidimProcessor& p);
    ~MetalidimEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress&) override;

private:
    void timerCallback() override;
    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    void showProjectMenu();
    void openMappingEditor();
    void refreshMapBox();
    void refreshKitBox();
    void openKitEditor();

    // One look-and-feel shared by all open editors; it is the default while any editor exists
    // (so menus and dialogs match) and is released with the last editor.
    struct SharedLookAndFeel {
        theme::LookAndFeel lnf;
        // Restores whatever was the default before (the studio app installs its own).
        juce::LookAndFeel* previous = &juce::LookAndFeel::getDefaultLookAndFeel();
        SharedLookAndFeel() { juce::LookAndFeel::setDefaultLookAndFeel(&lnf); }
        ~SharedLookAndFeel() { juce::LookAndFeel::setDefaultLookAndFeel(previous == &lnf ? nullptr : previous); }
    };
    juce::SharedResourcePointer<SharedLookAndFeel> sharedLnf;
    juce::Image background;
    MetalidimProcessor& proc;
    juce::TooltipWindow tooltips{this, 600};
    ControlPanel controls;
    Timeline timeline;
    DrumGrid grid;
    SectionInspector inspector;
    ExportBar exportBar;
    MixerView mixerView;

    juce::TextButton projectBtn{"Project"}, playBtn{"Play"}, stopBtn{"Stop"}, undoBtn{"Undo"}, redoBtn{"Redo"}, mapBtn{"Edit Map..."};
    juce::ToggleButton loopBtn{"Loop section"}, hostBtn{"Follow DAW"}, kitBtn{"Preview kit"}, midiBtn{"MIDI out"};
    juce::ComboBox mapBox, kitBox;
    juce::TextButton kitEditBtn{"Kit..."}, mixerBtn{"Mixer"};
    juce::Label mapLabel{"map", "MIDI map"};
    juce::Slider kitVolume;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> kitVolumeAttachment;
    juce::Label hostInfo, titleLabel;
    std::vector<mdm::DrumMap> maps;
    std::string mapBoxKey;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Component::SafePointer<juce::DialogWindow> mapWindow, kitWindow;
    juce::Array<juce::File> kitFiles;
};
