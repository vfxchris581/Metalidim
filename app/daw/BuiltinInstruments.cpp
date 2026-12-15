#include "BuiltinInstruments.h"

#include "metalidim/DrumMap.h"

namespace daw {

DrumKitDevice::DrumKitDevice() {
    artOf.fill(-1);
    const auto gm = mdm::DrumMap::factory("gm");
    for (int a = 0; a < mdm::kArticulationCount; ++a) {
        const int n = gm[static_cast<mdm::Articulation>(a)].note;
        if (n >= 0 && n < 128 && artOf[static_cast<size_t>(n)] < 0) artOf[static_cast<size_t>(n)] = a;
    }
    // Common extra GM notes.
    auto alias = [&](int note, mdm::Articulation a) { if (artOf[static_cast<size_t>(note)] < 0) artOf[static_cast<size_t>(note)] = static_cast<int>(a); };
    alias(35, mdm::Articulation::Kick);
    alias(40, mdm::Articulation::SnareRimshot);
    alias(37, mdm::Articulation::SnareSidestick);
    alias(57, mdm::Articulation::Crash2);
    alias(59, mdm::Articulation::RideEdge);
}

void DrumKitDevice::prepareToPlay(double sr, int block) {
    synth.prepare(sr, block);
    mixer.prepare(sr, block);
    synth.gain = 1.0f;
}

void DrumKitDevice::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    const int n = buffer.getNumSamples();
    buffer.clear();
    for (const auto m : midi) {
        const auto msg = m.getMessage();
        if (!msg.isNoteOn()) continue;
        const int a = artOf[static_cast<size_t>(msg.getNoteNumber())];
        if (a >= 0) synth.trigger(static_cast<mdm::Articulation>(a), msg.getVelocity(), m.samplePosition);
    }
    mixer.beginBlock(n);
    synth.render(mixer, n);
    mixer.process(buffer, n);
}

void BasicSynthDevice::prepareToPlay(double s, int) {
    sr = s > 0 ? s : 44100;
    for (auto& v : voices) v = {};
}

void BasicSynthDevice::render(juce::AudioBuffer<float>& b, int from, int to) {
    const float att = 1.0f / static_cast<float>(sr * 0.005), rel = static_cast<float>(1.0 - std::exp(-1.0 / (sr * 0.12)));
    for (auto& v : voices) {
        if (v.note < 0) continue;
        for (int i = from; i < to; ++i) {
            if (v.releasing) { v.env -= v.env * rel; if (v.env < 1e-4f) { v.note = -1; break; } }
            else v.env = std::min(1.0f, v.env + att);
            v.phase1 += v.inc; if (v.phase1 >= 1) v.phase1 -= 1;
            v.phase2 += v.inc * 1.006f; if (v.phase2 >= 1) v.phase2 -= 1;
            const float saw = (2 * v.phase1 - 1) * 0.5f + (2 * v.phase2 - 1) * 0.5f;
            const float y = v.lp.lp(saw) * v.env * v.vel * 0.18f;
            b.addSample(0, i, y);
            if (b.getNumChannels() > 1) b.addSample(1, i, y);
        }
    }
}

void BasicSynthDevice::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    buffer.clear();
    int pos = 0;
    for (const auto m : midi) {
        const int at = juce::jlimit(0, buffer.getNumSamples(), m.samplePosition);
        render(buffer, pos, at);
        pos = at;
        const auto msg = m.getMessage();
        if (msg.isNoteOn()) {
            Voice* v = nullptr;
            for (auto& x : voices) if (x.note < 0) { v = &x; break; }
            if (!v) v = &voices[0];
            *v = {};
            v->note = msg.getNoteNumber();
            v->vel = msg.getFloatVelocity();
            v->inc = static_cast<float>(juce::MidiMessage::getMidiNoteInHertz(v->note) / sr);
            v->lp.set(sr, std::min(18000.0, 600.0 + 5000.0 * v->vel), 0.9);
        } else if (msg.isNoteOff()) {
            for (auto& x : voices) if (x.note == msg.getNoteNumber() && !x.releasing) x.releasing = true;
        } else if (msg.isAllNotesOff() || msg.isAllSoundOff()) {
            for (auto& x : voices) x.releasing = true;
        }
    }
    render(buffer, pos, buffer.getNumSamples());
}

std::unique_ptr<juce::AudioProcessor> createBuiltin(const juce::String& id) {
    if (id == "drumkit") return std::make_unique<DrumKitDevice>();
    if (id == "synth") return std::make_unique<BasicSynthDevice>();
    return nullptr;
}

juce::String builtinName(const juce::String& id) {
    if (id == "drumkit") return "Metalidim Drum Kit";
    if (id == "synth") return "Basic Synth";
    return id;
}

juce::StringArray builtinInstrumentIds() { return {"drumkit", "synth"}; }

}  // namespace daw
