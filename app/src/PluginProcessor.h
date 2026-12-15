#pragma once
// The Metalidim audio processor: shared by the VST3 plugin and the standalone application.
// It owns the song model, plays the generated drum part as MIDI (and through the preview kit)
// locked to the host's musical timeline, and saves everything into the host project.
#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>

#include "AppState.h"
#include "DrumMixer.h"
#include "DrumSynth.h"
#include "KitPlayer.h"
#include "Playback.h"

class MetalidimProcessor : public juce::AudioProcessor, private juce::ChangeListener, private juce::Timer {
public:
    MetalidimProcessor();
    ~MetalidimProcessor() override;

    void prepareToPlay(double sampleRate, int blockSize) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Metalidim"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Default"; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    AppState state;
    juce::AudioProcessorValueTreeState params;

    // Transport (UI → audio).
    std::atomic<bool> internalPlaying{false};
    std::atomic<bool> loopSelection{false};
    std::atomic<bool> followHost{true};
    std::atomic<bool> previewKit{true};      // audio preview on/off
    std::atomic<bool> useSampleKit{false};   // false = built-in synth kit, true = the loaded sample kit
    std::atomic<bool> fillGapsWithSynth{true};
    mix::DrumMixer mixer;                  // console for the preview kit (UI writes its atomics)
    void setRoomReturn(float linear);      // "Built-in room" slider = room return fader
    float roomReturn() const;

    // Sample kits (message thread).
    void loadSampleKit(const mdm::SampleKitDef& def, const juce::File& file = {});
    void clearSampleKit();
    const mdm::SampleKitDef& sampleKitDef() const { return kitDef; }
    juce::File sampleKitFile() const { return kitFile; }
    bool hasSampleKit() const { return kitDef.sampleCount() > 0; }
    juce::String sampleKitStatus() const { return kitStatus; }
    std::function<void()> onKitLoaded;  // UI refresh hook (message thread)
    std::atomic<bool> midiOut{true};
    std::atomic<bool> syncTempoFromHost{true};
    void play(mdm::Tick from);
    void stop();
    void rebuildPlayback();
    void audition(mdm::Articulation a, int velocity);  // preview one drum (thread-safe)

    // Audio → UI.
    std::atomic<int64_t> playheadTick{-1};
    std::atomic<double> hostBpm{0};
    std::atomic<int> hostNum{0}, hostDen{0};
    std::atomic<bool> hostPlaying{false};
    bool isStandalone() const { return wrapperType == wrapperType_Standalone; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void changeListenerCallback(juce::ChangeBroadcaster*) override { rebuildPlayback(); }
    void timerCallback() override;
    void pushSettingsToParams();
    bool pullParamsIntoSettings();
    void emitRange(const PlaybackData& pd, mdm::Tick a, mdm::Tick b, int sampleStart, int sampleSpan, juce::MidiBuffer& out);
    void allNotesOff(juce::MidiBuffer& out, int samplePos);

    std::shared_ptr<const PlaybackData> playback;  // accessed with std::atomic_load/store
    DrumSynth synth;
    KitPlayer sampler;
    mdm::SampleKitDef kitDef;
    juce::File kitFile;
    juce::String kitStatus = "Built-in kit";
    juce::ThreadPool kitLoader{1};
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>>(true);
    int kitGeneration = 0;
    void previewTrigger(mdm::Articulation a, int velocity, int offset);
    double sampleRate = 44100;
    double internalPos = 0;   // fractional ticks: no drift from rounding per block
    mdm::Tick lastEnd = -1;
    bool wasPlaying = false;
    std::array<int, 128> activeNotes{};
    std::atomic<int64_t> pendingStart{-1};
    std::atomic<bool> pendingStop{false};
    bool pushingParams = false;
    juce::AbstractFifo auditionFifo{64};
    std::array<std::pair<int, int>, 64> auditionQueue{};
    std::array<int, 128> auditionOff{};  // samples until note-off for auditioned notes
};
