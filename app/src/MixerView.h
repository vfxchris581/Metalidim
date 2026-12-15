#pragma once
// The mixing console UI: 11 input strips, the room return and the master, with meters.
#include <juce_gui_extra/juce_gui_extra.h>

#include <memory>
#include <vector>

#include "DrumMixer.h"

class MetalidimProcessor;

class MixerView : public juce::Component, private juce::Timer {
public:
    explicit MixerView(MetalidimProcessor& p);
    ~MixerView() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void syncFromParams();  // after presets / state restore

    class Strip;

private:
    void timerCallback() override;
    MetalidimProcessor& proc;
    juce::Label title{"title", "MIXER"};
    juce::Label note;
    juce::TextButton resetBtn{"Reset"}, metalBtn{"Metal Mix"};
    std::vector<std::unique_ptr<Strip>> strips;
};
