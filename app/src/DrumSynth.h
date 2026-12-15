#pragma once
// Built-in synthesized kit. Modal synthesis for drums (damped inharmonic partials with pitch
// envelopes), filtered noise for snare wires and stick attacks, metallic oscillator banks and
// dense partial clouds for cymbals and a little saturation. No samples needed. The room
// reverb lives in the mixer (DrumMixer).
#include <juce_audio_basics/juce_audio_basics.h>

#include <array>
#include <vector>

#include "DrumMixer.h"
#include "metalidim/Types.h"

class DrumSynth {
public:
    void prepare(double sampleRate, int maxBlock);
    void trigger(mdm::Articulation a, int velocity, int sampleOffset);
    // Renders each drum into its mixer channel (DrumMixer::bus(stripOf(articulation))).
    void render(mix::DrumMixer& mixer, int num);
    void reset();
    float gain = 0.7f;
    float level = 0.55f;  // internal gain staging of the synthesized kit

    struct Svf {  // TPT state-variable filter
        float g = 0, k = 1, ic1 = 0, ic2 = 0;
        void set(double sr, double f, double q);
        float bp(float x);
        float hp(float x);
        float lp(float x);
        void clear() { ic1 = ic2 = 0; }
    };

private:
    struct Partial { float re, im, cr, ci, amp; };  // damped rotating phasor
    struct Voice {
        bool active = false;
        mdm::Articulation art{};
        int delay = 0;
        int age = 0;
        float vel = 1;
        float trim = 1;                 // per-drum mix balance
        float pan = 0.5f;
        float fade = 1;                 // > 0 while alive; choke ramps it down
        float fadeStep = 0;
        std::vector<Partial> partials;  // reserved at prepare, never reallocated on the audio thread
        double phase = 0, f0 = 0, fEnd = 0, sweep = 0;
        float bodyAmp = 0, bodyDecay = 0;
        float noiseAmp = 0, noiseDecay = 0;
        float clickAmp = 0, clickDecay = 0;
        float drive = 0;
        Svf noiseFilter, noiseHp, clickFilter;
        std::array<double, 6> metalPhase{};
        std::array<double, 6> metalInc{};
        float metalAmp = 0, metalDecay = 0;
        Svf metalBp, metalHp;
    };
    void setup(Voice& v);
    float tick(Voice& v);
    void choke(mdm::KitPiece piece, mdm::Articulation except);

    double sr = 44100;
    std::array<Voice, 40> voices{};
    juce::Random rnd{1234};
};
