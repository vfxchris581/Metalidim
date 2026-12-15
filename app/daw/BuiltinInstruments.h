#pragma once
// Built-in devices, so MIDI tracks make sound without any third-party plugin:
//  - "Metalidim Drum Kit": the synthesized metal kit, played from General MIDI drum notes.
//  - "Basic Synth": a polyphonic two-oscillator synth with filter and envelope.
#include <juce_audio_processors/juce_audio_processors.h>

#include <memory>

#include "../src/DrumMixer.h"
#include "../src/DrumSynth.h"

namespace daw {

class BuiltinDevice : public juce::AudioProcessor {
public:
    BuiltinDevice() : juce::AudioProcessor(BusesProperties().withOutput("Out", juce::AudioChannelSet::stereo(), true)) {}
    bool hasEditor() const override { return false; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 1.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void releaseResources() override {}
    void getStateInformation(juce::MemoryBlock&) override {}
    void setStateInformation(const void*, int) override {}
};

class DrumKitDevice : public BuiltinDevice {
public:
    DrumKitDevice();
    const juce::String getName() const override { return "Metalidim Drum Kit"; }
    void prepareToPlay(double sr, int block) override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

private:
    DrumSynth synth;
    mix::DrumMixer mixer;
    std::array<int, 128> artOf{};
};

class BasicSynthDevice : public BuiltinDevice {
public:
    const juce::String getName() const override { return "Basic Synth"; }
    void prepareToPlay(double sr, int block) override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

private:
    struct Voice {
        int note = -1;
        float vel = 0, env = 0, phase1 = 0, phase2 = 0, inc = 0;
        bool releasing = false;
        DrumSynth::Svf lp;
        float lpZ = 0;
    };
    void render(juce::AudioBuffer<float>& b, int from, int to);
    double sr = 44100;
    std::array<Voice, 16> voices{};
};

// Creates a built-in device by id ("drumkit", "synth"); nullptr for unknown ids.
std::unique_ptr<juce::AudioProcessor> createBuiltin(const juce::String& id);
juce::String builtinName(const juce::String& id);
juce::StringArray builtinInstrumentIds();

}  // namespace daw
