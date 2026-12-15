#pragma once
// Built-in preview kit: a small synthesized drum set so the generator can be auditioned without a
// drum library. Real drum libraries are driven through the plugin's MIDI output.
#include <juce_audio_basics/juce_audio_basics.h>

#include <array>

#include "metalidim/Types.h"

class DrumSynth {
public:
    void prepare(double sampleRate);
    void trigger(mdm::Articulation a, int velocity, int sampleOffset);
    void choke(mdm::Articulation a);
    void render(juce::AudioBuffer<float>& buffer, int start, int num);
    void reset();
    float gain = 0.7f;

private:
    struct Voice {
        bool active = false;
        mdm::Articulation art{};
        int delay = 0;          // samples until the voice starts (sample-accurate triggering)
        double t = 0;           // seconds since start
        float amp = 0;
        double phase = 0;
        float lp = 0, hp = 0, hpPrev = 0;
        float pan = 0.5f;
    };
    float sampleVoice(Voice& v);
    double sr = 44100;
    std::array<Voice, 48> voices{};
    juce::Random rnd;
};
