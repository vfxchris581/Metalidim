#pragma once
// Tuner (guitar and bass) and metronome settings.
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include "Session.h"

namespace daw {

// Pitch detection (YIN). Returns the fundamental in Hz, or 0 when there is no clear pitch.
double detectPitch(const float* samples, int num, double sampleRate, double minHz = 25.0, double maxHz = 1400.0);

struct Tuning {
    const char* name;
    std::vector<int> notes;  // MIDI notes, lowest string first
};
struct TunerInstrument {
    const char* name;
    std::vector<Tuning> tunings;
};
const std::vector<TunerInstrument>& tunerInstruments();

class TunerComponent : public juce::Component, private juce::Timer {
public:
    TunerComponent(Session& s, juce::AudioDeviceManager* devices);
    ~TunerComponent() override;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void fillInputs();
    Session& session;
    juce::AudioDeviceManager* devices;
    juce::ComboBox input, instrument, tuning;
    juce::Slider reference;
    juce::Label inputLabel{"i", "Input"}, refLabel{"r", "A4 ="};
    std::vector<float> buffer = std::vector<float>(8192);
    std::vector<double> history;
    double freq = 0, shown = 0;
    int note = -1;
    double cents = 0;
    float level = 0;
};

class MetronomeComponent : public juce::Component {
public:
    explicit MetronomeComponent(Session& s);
    void resized() override;
    void paint(juce::Graphics&) override;

private:
    void load();
    void store();
    void chooseSample(bool accent);
    Session& session;
    juce::ComboBox sound, subdivision, countIn;
    juce::Slider volume;
    juce::ToggleButton enabled{"Metronome on"}, accent{"Accent the first beat of the bar"}, onPlay{"Click while playing"},
        onRecord{"Click while recording"}, countInPlay{"Count in when pressing Play too"};
    juce::TextButton accentBtn, beatBtn, clearBtn{"Clear samples"};
    juce::Label labels[5];
    std::unique_ptr<juce::FileChooser> chooser;
};

}  // namespace daw
