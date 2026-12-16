#pragma once
// Mixer: one strip per track plus the master: instrument slot, eight insert slots (VST3
// effects), pan, fader, peak meter, mute/solo/arm.
#include <juce_gui_extra/juce_gui_extra.h>

#include "ChannelStrip.h"
#include "Session.h"

namespace daw {

class MixerPanel : public juce::Component, private juce::ChangeListener, private juce::Timer {
public:
    explicit MixerPanel(Session& s);
    ~MixerPanel() override;
    void resized() override;
    void paint(juce::Graphics&) override;
    std::function<void(int track)> chooseInstrument;          // -> MainComponent
    std::function<void(int track, int slot)> insertClicked;   // -> MainComponent
    std::function<void(std::shared_ptr<Device>)> openEditor;
    std::function<void()> onPopOut;   // shows a "Pop out" button when set
    bool opaque = false;              // in its own window: paint a solid background

private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    void rebuild();
    Session& session;
    juce::Viewport viewport;
    juce::TextButton popOutBtn{"Pop out"};
    juce::Label title{"t", "MIXER"};
    juce::Component holder;
    std::vector<std::unique_ptr<ChannelStrip>> strips;
};

}  // namespace daw
