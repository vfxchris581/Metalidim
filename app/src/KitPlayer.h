#pragma once
// Sample playback for user kits: velocity layers, round robins (never the same sample twice in
// a row), per-drum gain/pan/tune/decay, hi-hat and crash choking, click-free voice stealing.
// Kits load on a background thread and are swapped in without locking the audio thread.
#include <juce_audio_formats/juce_audio_formats.h>

#include <atomic>
#include <memory>

#include "DrumMixer.h"
#include "metalidim/SampleKit.h"

struct LoadedKit {
    struct Sample { juce::AudioBuffer<float> audio; double sampleRate = 44100; std::string path; };
    struct Layer { int velLo, velHi; std::vector<std::shared_ptr<const Sample>> rr; };
    struct Slot { std::vector<Layer> layers; float gain = 1, pan = 0; double rate = 1; double decay = 1; };
    mdm::SampleKitDef def;
    std::array<Slot, mdm::kArticulationCount> slots;
    std::array<int, mdm::kArticulationCount> resolved{};  // articulation actually used (-1 = none)
    juce::StringArray missing;                             // files that could not be read
    int64_t bytes = 0;
};

// Loads every file of a kit definition (shared files are read once). Runs off the audio thread.
// Samples already in `previous` are reused, so mix changes (gain/pan/tune/decay) are instant.
std::shared_ptr<const LoadedKit> loadKit(const mdm::SampleKitDef& def, juce::AudioFormatManager& formats,
                                        std::shared_ptr<const LoadedKit> previous = nullptr);

class KitPlayer {
public:
    void prepare(double sampleRate);
    void setKit(std::shared_ptr<const LoadedKit> kit);           // any thread
    std::shared_ptr<const LoadedKit> kit() const { return std::atomic_load(&pending); }
    bool canPlay(mdm::Articulation a) const;                     // audio thread, after beginBlock()
    void beginBlock();                                           // audio thread: picks up a new kit
    void trigger(mdm::Articulation a, int velocity, int offset); // audio thread
    void render(mix::DrumMixer& mixer, int num);  // each drum into its mixer channel
    void reset();
    float gain = 0.8f;
    std::shared_ptr<const LoadedKit> takeRetired();              // message thread: release old kits there

private:
    struct Voice {
        const LoadedKit::Sample* sample = nullptr;
        double pos = 0, rate = 1;
        float gl = 1, gr = 1;
        float fade = 1, fadeStep = 0;
        double fadeStart = 1e18;     // sample position where the decay fade begins
        double fadeLen = 1;
        int delay = 0;
        mdm::Articulation art{};
        bool active = false;
        int age = 0;
    };
    void choke(mdm::KitPiece piece, mdm::Articulation except, double ms);

    double sr = 44100;
    std::shared_ptr<const LoadedKit> pending;   // set by setKit (atomic access)
    std::shared_ptr<const LoadedKit> current;   // audio thread only
    std::shared_ptr<const LoadedKit> retired;   // atomic access
    std::array<Voice, 64> voices{};
    std::array<std::array<int, 16>, mdm::kArticulationCount> lastRR{};
    juce::Random rnd{77};
};
