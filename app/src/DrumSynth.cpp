#include "DrumSynth.h"

#include <cmath>

using mdm::Articulation;

namespace {
struct Params { double decay; double f0; double f1; double sweep; float noise; float tone; float hpCut; float pan; };
Params paramsFor(Articulation a) {
    switch (a) {
        case Articulation::Kick: return {0.32, 48, 160, 28, 0.05f, 1.0f, 0.0f, 0.5f};
        case Articulation::SnareCenter: case Articulation::SnareRimshot:
            return {0.20, 185, 260, 40, 0.75f, 0.45f, 0.15f, 0.48f};
        case Articulation::SnareGhost: return {0.10, 185, 240, 40, 0.6f, 0.35f, 0.15f, 0.48f};
        case Articulation::SnareSidestick: return {0.05, 900, 900, 1, 0.2f, 0.8f, 0.3f, 0.48f};
        case Articulation::HiHatClosed: case Articulation::HiHatTight: return {0.045, 0, 0, 1, 1.0f, 0.0f, 0.85f, 0.35f};
        case Articulation::HiHatOpen: return {0.32, 0, 0, 1, 1.0f, 0.0f, 0.8f, 0.35f};
        case Articulation::HiHatPedal: case Articulation::HiHatPedalSplash: return {0.03, 0, 0, 1, 0.8f, 0.0f, 0.85f, 0.35f};
        case Articulation::RideBow: case Articulation::RideEdge: return {0.6, 3800, 3800, 1, 0.55f, 0.25f, 0.75f, 0.68f};
        case Articulation::RideBell: return {0.7, 2500, 2500, 1, 0.25f, 0.8f, 0.6f, 0.68f};
        case Articulation::Crash1: case Articulation::Crash2: return {1.4, 0, 0, 1, 1.0f, 0.0f, 0.55f, a == Articulation::Crash1 ? 0.3f : 0.7f};
        case Articulation::China: case Articulation::Stack: return {0.9, 0, 0, 1, 1.0f, 0.0f, 0.45f, 0.78f};
        case Articulation::Splash: return {0.5, 0, 0, 1, 1.0f, 0.0f, 0.7f, 0.4f};
        case Articulation::Tom1: return {0.35, 190, 260, 20, 0.12f, 1.0f, 0.0f, 0.42f};
        case Articulation::Tom2: return {0.38, 150, 210, 20, 0.12f, 1.0f, 0.0f, 0.52f};
        case Articulation::Tom3: return {0.42, 120, 170, 20, 0.12f, 1.0f, 0.0f, 0.6f};
        case Articulation::FloorTom1: return {0.5, 92, 130, 20, 0.12f, 1.0f, 0.0f, 0.66f};
        case Articulation::FloorTom2: return {0.55, 75, 110, 20, 0.12f, 1.0f, 0.0f, 0.72f};
        case Articulation::Crash1Choke: case Articulation::Crash2Choke: case Articulation::Count: break;
    }
    return {0.1, 0, 0, 1, 0.0f, 0.0f, 0.0f, 0.5f};
}
}  // namespace

void DrumSynth::prepare(double sampleRate) { sr = sampleRate > 0 ? sampleRate : 44100; reset(); }
void DrumSynth::reset() { for (auto& v : voices) v.active = false; }

void DrumSynth::choke(Articulation a) {
    const auto piece = mdm::pieceOf(a);
    for (auto& v : voices) if (v.active && mdm::pieceOf(v.art) == piece) v.amp *= 0.02f;
}

void DrumSynth::trigger(Articulation a, int velocity, int offset) {
    if (a == Articulation::Crash1Choke) { choke(Articulation::Crash1); return; }
    if (a == Articulation::Crash2Choke) { choke(Articulation::Crash2); return; }
    // Closing the hi-hat chokes an open hat.
    if (a == Articulation::HiHatClosed || a == Articulation::HiHatTight || a == Articulation::HiHatPedal)
        for (auto& v : voices) if (v.active && v.art == Articulation::HiHatOpen) v.amp *= 0.05f;
    Voice* slot = &voices[0];
    for (auto& v : voices) { if (!v.active) { slot = &v; break; } if (v.t > slot->t) slot = &v; }
    *slot = Voice{};
    slot->active = true;
    slot->art = a;
    slot->delay = juce::jmax(0, offset);
    const float vel = static_cast<float>(velocity) / 127.0f;
    slot->amp = vel * vel;
    slot->pan = paramsFor(a).pan;
}

float DrumSynth::sampleVoice(Voice& v) {
    const Params p = paramsFor(v.art);
    const double env = std::exp(-v.t / p.decay * 3.0);
    if (env < 0.0005) { v.active = false; return 0; }
    float out = 0;
    if (p.tone > 0) {
        const double f = p.f0 + (p.f1 - p.f0) * std::exp(-v.t * p.sweep);
        v.phase += f / sr;
        out += static_cast<float>(std::sin(v.phase * juce::MathConstants<double>::twoPi)) * p.tone;
        if (v.art == Articulation::RideBell || v.art == Articulation::RideBow)
            out += static_cast<float>(std::sin(v.phase * 2.76 * juce::MathConstants<double>::twoPi)) * 0.4f * p.tone;
    }
    if (p.noise > 0) {
        float n = rnd.nextFloat() * 2.0f - 1.0f;
        // One-pole high-pass for metallic cymbals.
        v.hp = p.hpCut * (v.hp + n - v.hpPrev);
        v.hpPrev = n;
        out += (p.hpCut > 0 ? v.hp : n) * p.noise;
    }
    if (v.art == Articulation::Kick && v.t < 0.004) out += (rnd.nextFloat() * 2 - 1) * 0.6f;  // beater click
    v.t += 1.0 / sr;
    return out * static_cast<float>(env) * v.amp;
}

void DrumSynth::render(juce::AudioBuffer<float>& buffer, int start, int num) {
    const int chans = buffer.getNumChannels();
    if (chans == 0) return;
    for (auto& v : voices) {
        if (!v.active) continue;
        for (int i = 0; i < num; ++i) {
            if (v.delay > 0) { --v.delay; continue; }
            const float s = sampleVoice(v) * gain;
            if (chans == 1) buffer.addSample(0, start + i, s);
            else {
                buffer.addSample(0, start + i, s * std::sqrt(1.0f - v.pan));
                buffer.addSample(1, start + i, s * std::sqrt(v.pan));
            }
            if (!v.active) break;
        }
    }
}
