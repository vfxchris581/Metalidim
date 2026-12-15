#pragma once
// Digital mixing console for the preview kit (built-in synth or sample kit).
//
// 11 input channels (kick, snare, hi-hat, five toms, ride, crashes, china/FX), a room reverb
// return and a master bus. Every input strip has a phase switch, high-pass filter, gate,
// 3-band EQ (low shelf, sweepable mid bell, high shelf), compressor with auto make-up, a
// post-fader room send, pan, mute/solo and a fader with metering. The master has a glue bus
// compressor, the master fader and the output limiter.
//
// Parameters are atomics written by the UI and read by the audio thread once per block.
// The console only shapes Metalidim's own preview sound; MIDI sent to your drum library is
// unaffected.
#include <juce_audio_basics/juce_audio_basics.h>

#include <array>
#include <atomic>

#include "metalidim/Json.h"
#include "metalidim/Types.h"

namespace mix {

enum Strip : int { Kick, Snare, HiHat, Tom1, Tom2, Tom3, Floor1, Floor2, Ride, Crash, China, kInputs, Room = kInputs, Master, kStrips };

const char* stripName(int s);
const char* stripId(int s);
int stripOf(mdm::Articulation a);  // input channel that an articulation plays through

struct StripParams {
    std::atomic<float> fader{0};      // dB, -60 = -inf
    std::atomic<float> pan{0};        // -1 .. 1
    std::atomic<float> hpf{20};       // Hz, 20 = off
    std::atomic<float> low{0};        // dB, shelf at 100 Hz
    std::atomic<float> mid{0};        // dB, bell
    std::atomic<float> midFreq{1000}; // Hz
    std::atomic<float> high{0};       // dB, shelf at 8 kHz
    std::atomic<float> gate{-80};     // dB threshold, -80 = off
    std::atomic<float> comp{0};       // 0 .. 1 amount (inputs: channel comp, master: glue)
    std::atomic<float> send{0};       // room send, dB (-60 = off). Room strip: size 0..1
    std::atomic<float> damp{0.5f};    // room strip only: damping 0..1
    std::atomic<bool> mute{false}, solo{false}, phase{false};
};

struct Meter {
    std::atomic<float> peakL{0}, peakR{0};  // linear, set by the audio thread
    std::atomic<float> gr{0};               // compressor/gate reduction in dB (positive)
};

class DrumMixer {
public:
    DrumMixer();
    void prepare(double sampleRate, int maxBlock);
    void reset();
    // Input buses the kit renders into (one stereo buffer per input strip + room).
    juce::AudioBuffer<float>& bus(int strip) { return buses[static_cast<size_t>(strip)]; }
    void beginBlock(int num);                          // clears the input buses (grows them if needed)
    void process(juce::AudioBuffer<float>& out, int num);  // mixes the buses into `out` (adds)

    std::array<StripParams, kStrips> params;
    std::array<Meter, kStrips> meters;

    void resetToDefaults();
    void loadMetalPreset();   // a punchy starting point for metal
    mdm::Json toJson() const;
    void fromJson(const mdm::Json& j);
    bool anySolo() const;

    // Background: the room return fader and the kit editor's "Built-in room" slider are the same control.
    static float dbToGain(float db) { return db <= -59.9f ? 0.0f : std::pow(10.0f, db / 20.0f); }

private:
    struct Biquad {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
        float z1[2]{}, z2[2]{};
        void clear() { z1[0] = z1[1] = z2[0] = z2[1] = 0; }
        float run(float x, int c) {
            const float y = b0 * x + z1[c];
            z1[c] = b1 * x - a1 * y + z2[c];
            z2[c] = b2 * x - a2 * y;
            return y;
        }
    };
    struct Dyn {  // gate + compressor state
        float env = 0, gateGain = 0, holdLeft = 0, grDb = 0;
    };
    struct StripDsp {
        Biquad hp, lo, mid, hi;
        float cHpf = -1, cLow = -99, cMid = -99, cMidF = -1, cHigh = -99;
        bool hpOn = false, loOn = false, midOn = false, hiOn = false;
        Dyn dyn;
        float gl = 1, gr = 1, sendGain = 0;  // smoothed
        float peakL = 0, peakR = 0;
    };
    void updateFilters(int s);
    void processStrip(int s, juce::AudioBuffer<float>& b, int num, bool audible);

    double sr = 44100;
    std::array<juce::AudioBuffer<float>, kInputs + 1> buses;  // inputs + room bus
    std::array<StripDsp, kStrips> dsp;
    juce::Reverb reverb;
    float lastSize = -1, lastDamp = -1;
    Dyn masterDyn;
};

}  // namespace mix
