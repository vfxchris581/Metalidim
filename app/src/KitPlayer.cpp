#include "KitPlayer.h"

#include <cmath>
#include <map>

using mdm::Articulation;

std::shared_ptr<const LoadedKit> loadKit(const mdm::SampleKitDef& def, juce::AudioFormatManager& formats,
                                        std::shared_ptr<const LoadedKit> previous) {
    auto kit = std::make_shared<LoadedKit>();
    kit->def = def;
    std::map<std::string, std::shared_ptr<const LoadedKit::Sample>> cache;
    std::map<std::string, std::shared_ptr<const LoadedKit::Sample>> reuse;
    if (previous)
        for (const auto& slot : previous->slots)
            for (const auto& l : slot.layers)
                for (const auto& s : l.rr) reuse[s->path] = s;
    auto read = [&](const std::string& path) -> std::shared_ptr<const LoadedKit::Sample> {
        if (auto it = cache.find(path); it != cache.end()) return it->second;
        if (auto it = reuse.find(path); it != reuse.end()) {
            kit->bytes += static_cast<int64_t>(it->second->audio.getNumSamples()) * it->second->audio.getNumChannels() * 4;
            return cache[path] = it->second;
        }
        std::shared_ptr<const LoadedKit::Sample> result;
        juce::File f(juce::String::fromUTF8(path.c_str()));
        if (std::unique_ptr<juce::AudioFormatReader> r{f.existsAsFile() ? formats.createReaderFor(f) : nullptr}) {
            // Drum one-shots: cap at 20 s so a mistaken loop or stem cannot exhaust memory.
            const auto len = static_cast<int>(juce::jmin<juce::int64>(r->lengthInSamples, static_cast<juce::int64>(r->sampleRate * 20)));
            auto s = std::make_shared<LoadedKit::Sample>();
            const int ch = static_cast<int>(juce::jlimit<unsigned>(1, 2, r->numChannels));
            s->audio.setSize(ch, juce::jmax(1, len));
            r->read(&s->audio, 0, len, 0, true, ch > 1);
            s->sampleRate = r->sampleRate;
            s->path = path;
            // Trim leading silence (below -60 dB) so the hit lands on time.
            int first = 0;
            const float thresh = 0.001f;
            for (; first < len; ++first) {
                bool loud = false;
                for (int c = 0; c < ch; ++c) loud |= std::abs(s->audio.getSample(c, first)) > thresh;
                if (loud) break;
            }
            first = juce::jmax(0, first - 16);
            if (first > 0 && first < len) {
                juce::AudioBuffer<float> trimmed(ch, len - first);
                for (int c = 0; c < ch; ++c) trimmed.copyFrom(c, 0, s->audio, c, first, len - first);
                s->audio = std::move(trimmed);
            }
            kit->bytes += static_cast<int64_t>(s->audio.getNumSamples()) * ch * 4;
            result = s;
        } else {
            kit->missing.add(f.getFullPathName());
        }
        cache[path] = result;
        return result;
    };
    for (int i = 0; i < mdm::kArticulationCount; ++i) {
        const auto& slotDef = def.slots[static_cast<size_t>(i)];
        auto& slot = kit->slots[static_cast<size_t>(i)];
        slot.gain = juce::Decibels::decibelsToGain(static_cast<float>(slotDef.gainDb));
        slot.pan = static_cast<float>(slotDef.pan);
        slot.rate = std::pow(2.0, slotDef.tune / 12.0);
        slot.decay = slotDef.decay;
        for (const auto& l : slotDef.layers) {
            LoadedKit::Layer layer{l.velLo, l.velHi, {}};
            for (const auto& f : l.files) if (auto s = read(f)) layer.rr.push_back(s);
            if (!layer.rr.empty()) slot.layers.push_back(std::move(layer));
        }
    }
    // Resolution uses what actually loaded (a missing file must not leave a silent slot).
    mdm::SampleKitDef loadedDef = def;
    for (int i = 0; i < mdm::kArticulationCount; ++i)
        if (kit->slots[static_cast<size_t>(i)].layers.empty()) loadedDef.slots[static_cast<size_t>(i)].layers.clear();
    for (int i = 0; i < mdm::kArticulationCount; ++i) {
        const auto r = loadedDef.resolve(static_cast<Articulation>(i));
        kit->resolved[static_cast<size_t>(i)] = r == Articulation::Count ? -1 : static_cast<int>(r);
    }
    return kit;
}

void KitPlayer::prepare(double sampleRate) {
    sr = sampleRate > 0 ? sampleRate : 44100;
    reset();
}

void KitPlayer::reset() { for (auto& v : voices) v.active = false; }

void KitPlayer::setKit(std::shared_ptr<const LoadedKit> k) { std::atomic_store(&pending, std::move(k)); }

std::shared_ptr<const LoadedKit> KitPlayer::takeRetired() { return std::atomic_exchange(&retired, std::shared_ptr<const LoadedKit>()); }

void KitPlayer::beginBlock() {
    auto p = std::atomic_load(&pending);
    if (p == current) return;
    for (auto& v : voices) v.active = false;  // voices point into the old kit's buffers
    // Hand the old kit to the message thread for deallocation (never free audio on this thread).
    auto old = std::move(current);
    current = std::move(p);
    if (old) {
        auto prev = std::atomic_exchange(&retired, old);
        (void)prev;  // if the UI has not collected the previous one yet, it is released here (rare)
    }
}

bool KitPlayer::canPlay(Articulation a) const {
    if (!current || a == Articulation::Count) return false;
    return current->resolved[static_cast<size_t>(a)] >= 0;
}

void KitPlayer::choke(mdm::KitPiece piece, Articulation except, double ms) {
    for (auto& v : voices)
        if (v.active && v.delay == 0 && mdm::pieceOf(v.art) == piece && v.art != except && v.fadeStep <= 0.0f)
            v.fadeStep = 1.0f / static_cast<float>(ms * 0.001 * sr);
}

void KitPlayer::trigger(Articulation a, int velocity, int offset) {
    using A = Articulation;
    if (a == A::Crash1Choke && !canPlay(a)) { choke(mdm::KitPiece::CrashL, A::Count, 15); return; }
    if (a == A::Crash2Choke && !canPlay(a)) { choke(mdm::KitPiece::CrashR, A::Count, 15); return; }
    if (a == A::Crash1Choke) choke(mdm::KitPiece::CrashL, A::Crash1Choke, 15);
    if (a == A::Crash2Choke) choke(mdm::KitPiece::CrashR, A::Crash2Choke, 15);
    if (a == A::HiHatClosed || a == A::HiHatTight || a == A::HiHatPedal) choke(mdm::KitPiece::HiHat, a, 20);
    if (!canPlay(a)) return;
    const int ri = current->resolved[static_cast<size_t>(a)];
    const auto& slot = current->slots[static_cast<size_t>(ri)];
    velocity = juce::jlimit(1, 127, velocity);
    // Layer containing the velocity (or the nearest one).
    size_t li = 0;
    int best = 1000;
    for (size_t i = 0; i < slot.layers.size(); ++i) {
        const auto& l = slot.layers[i];
        const int d = velocity < l.velLo ? l.velLo - velocity : (velocity > l.velHi ? velocity - l.velHi : 0);
        if (d < best) { best = d; li = i; }
    }
    const auto& layer = slot.layers[li];
    // Round robin: random, but never the same sample twice in a row.
    auto& last = lastRR[static_cast<size_t>(ri)][li % 16];
    int pick = 0;
    if (layer.rr.size() > 1) {
        pick = rnd.nextInt(static_cast<int>(layer.rr.size()) - 1);
        if (pick >= last) ++pick;
    }
    last = pick;
    // Loudness: one layer → full dynamic curve; several layers → gentle scaling inside the layer.
    float amp;
    if (slot.layers.size() == 1) amp = std::pow(velocity / 127.0f, 1.35f);
    else {
        const float span = static_cast<float>(juce::jmax(1, layer.velHi - layer.velLo));
        amp = 0.62f + 0.38f * static_cast<float>(juce::jlimit(0, layer.velHi - layer.velLo, velocity - layer.velLo)) / span;
        amp *= std::pow(static_cast<float>(layer.velHi) / 127.0f, 0.35f);
    }
    amp *= slot.gain;
    // Free voice, else steal the oldest (quick fade on the stolen voice would need a second slot;
    // stealing the oldest, quietest sound keeps clicks inaudible in practice).
    Voice* v = nullptr;
    for (auto& x : voices) if (!x.active) { v = &x; break; }
    if (!v) { v = &voices[0]; for (auto& x : voices) if (x.age > v->age) v = &x; }
    // Limit overlapping hits of one articulation (a real cymbal/drum cannot ring 10 times at once).
    int same = 0;
    Voice* oldestSame = nullptr;
    for (auto& x : voices)
        if (x.active && x.art == a) { ++same; if (!oldestSame || x.age > oldestSame->age) oldestSame = &x; }
    if (same >= 6 && oldestSame && oldestSame->fadeStep <= 0.0f) oldestSame->fadeStep = 1.0f / static_cast<float>(0.01 * sr);
    const auto* sample = layer.rr[static_cast<size_t>(pick)].get();
    v->sample = sample;
    v->pos = 0;
    v->rate = sample->sampleRate / sr * slot.rate;
    const float pan = juce::jlimit(-1.0f, 1.0f, slot.pan);
    v->gl = amp * std::sqrt(0.5f * (1.0f - pan)) * 1.41421356f;
    v->gr = amp * std::sqrt(0.5f * (1.0f + pan)) * 1.41421356f;
    v->fade = 1;
    v->fadeStep = 0;
    const double len = sample->audio.getNumSamples();
    if (slot.decay < 0.999) {
        v->fadeStart = len * slot.decay;
        v->fadeLen = juce::jmax(0.01 * sample->sampleRate, len * slot.decay * 0.3);
    } else {
        v->fadeStart = 1e18;
        v->fadeLen = 1;
    }
    v->delay = juce::jmax(0, offset);
    v->art = a;
    v->age = 0;
    v->active = true;
}

void KitPlayer::render(juce::AudioBuffer<float>& buffer, int start, int num) {
    const int chans = buffer.getNumChannels();
    if (chans == 0 || !current) return;
    for (auto& v : voices) {
        if (!v.active) continue;
        const auto& audio = v.sample->audio;
        const int len = audio.getNumSamples();
        const float* s0 = audio.getReadPointer(0);
        const float* s1 = audio.getReadPointer(audio.getNumChannels() > 1 ? 1 : 0);
        for (int i = 0; i < num; ++i) {
            if (v.delay > 0) { --v.delay; continue; }
            const int idx = static_cast<int>(v.pos);
            if (idx >= len - 1) { v.active = false; break; }
            const float frac = static_cast<float>(v.pos - idx);
            float l = s0[idx] + (s0[idx + 1] - s0[idx]) * frac;
            float r = s1[idx] + (s1[idx + 1] - s1[idx]) * frac;
            float env = v.fade;
            if (v.pos > v.fadeStart) {
                const double t = (v.pos - v.fadeStart) / v.fadeLen;
                if (t >= 1) { v.active = false; break; }
                env *= static_cast<float>(1.0 - t);
            }
            if (v.fadeStep > 0) {
                v.fade -= v.fadeStep;
                if (v.fade <= 0) { v.active = false; break; }
            }
            l *= env * v.gl * gain;
            r *= env * v.gr * gain;
            if (chans == 1) buffer.addSample(0, start + i, 0.5f * (l + r));
            else { buffer.addSample(0, start + i, l); buffer.addSample(1, start + i, r); }
            v.pos += v.rate;
        }
        ++v.age;
    }
}
