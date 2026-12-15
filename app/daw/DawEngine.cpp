#include "DawEngine.h"

#include "../src/PluginProcessor.h"

namespace daw {

const char* trackTypeName(TrackType t) {
    switch (t) {
        case TrackType::Audio: return "Audio";
        case TrackType::Midi: return "MIDI";
        case TrackType::Drums: return "Drums";
    }
    return "?";
}

struct DawEngine::RateNotifier : juce::AsyncUpdater {
    DawEngine& e;
    explicit RateNotifier(DawEngine& en) : e(en) {}
    void handleAsyncUpdate() override { if (e.onSampleRateChanged) e.onSampleRateChanged(); }
};

DawEngine::DawEngine() : notifier(std::make_unique<RateNotifier>(*this)) {
    std::atomic_store(&current, std::shared_ptr<const Snapshot>(std::make_shared<Snapshot>()));
    prepareOffline(44100, 512);
}

DawEngine::~DawEngine() = default;

void DawEngine::publish(std::shared_ptr<const Snapshot> s) {
    auto old = std::atomic_exchange(&current, std::move(s));
    if (old) retired.push_back(std::move(old));
    collectGarbage();
}

void DawEngine::collectGarbage() {
    // A snapshot can be freed once only this list holds it (the audio thread copies the
    // pointer for the duration of a block), so plugins are never destroyed on the audio thread.
    retired.erase(std::remove_if(retired.begin(), retired.end(), [](const auto& p) { return p.use_count() == 1; }), retired.end());
}

void DawEngine::play() { playing = true; }

void DawEngine::stop() {
    if (playing.load()) stopRequested = true;
    else locate(0);  // stop while stopped returns to the start
    if (offlineMode.load() || !deviceRunning.load()) { playing = false; stopRequested = false; }
}

void DawEngine::locate(double beat) {
    const double spb = sr.load() * 60.0 / std::atomic_load(&current)->bpm;
    const auto target = static_cast<int64_t>(std::max(0.0, beat) * spb);
    if (!deviceRunning.load() || offlineMode.load()) pos = target;
    locateTo = target;
}

double DawEngine::positionBeats() const {
    const double spb = sr.load() * 60.0 / std::atomic_load(&current)->bpm;
    return static_cast<double>(pos.load()) / spb;
}

void DawEngine::prepareProcessor(juce::AudioProcessor& p) const {
    p.setRateAndBufferSizeDetails(sr.load(), block.load());
    p.prepareToPlay(sr.load(), block.load());
}

std::vector<std::shared_ptr<juce::AudioProcessor>> DawEngine::allProcessors(const Snapshot& s) const {
    std::vector<std::shared_ptr<juce::AudioProcessor>> v;
    for (const auto& t : s.tracks) {
        if (t.generator) v.push_back(t.generator);
        if (t.instrument.proc) v.push_back(t.instrument.proc);
        for (const auto& i : t.inserts) if (i.proc) v.push_back(i.proc);
    }
    for (const auto& i : s.master) if (i.proc) v.push_back(i.proc);
    return v;
}

void DawEngine::prepareAll(const Snapshot& s) {
    const int b = block.load();
    trackBuf.setSize(kMaxChannels, b, false, true, false);
    genBuf.setSize(2, b, false, true, false);
    masterBuf.setSize(2, b, false, true, false);
    mixBuf.setSize(2, b, false, true, false);
    zeros.setSize(2, b, false, true, false);
    zeros.clear();
    trackMidi.ensureSize(4096);
    genMidi.ensureSize(4096);
    liveMidi.ensureSize(4096);
    for (auto& p : allProcessors(s)) prepareProcessor(*p);
}

void DawEngine::audioDeviceAboutToStart(juce::AudioIODevice* device) {
    const double oldRate = sr.load();
    sr = device->getCurrentSampleRate();
    block = device->getCurrentBufferSizeSamples();
    latency = device->getInputLatencyInSamples() + device->getOutputLatencyInSamples();
    outLatency = device->getOutputLatencyInSamples();
    midiCollector.reset(sr.load());
    prepareAll(*std::atomic_load(&current));
    deviceRunning = true;
    if (std::abs(oldRate - sr.load()) > 0.5) notifier->triggerAsyncUpdate();
}

void DawEngine::audioDeviceStopped() {
    deviceRunning = false;
    for (auto& p : allProcessors(*std::atomic_load(&current))) p->releaseResources();
}

void DawEngine::prepareOffline(double rate, int blk) {
    const double oldRate = sr.load();
    sr = rate;
    block = blk;
    latency = 0;
    midiCollector.reset(rate);
    prepareAll(*std::atomic_load(&current));
    if (std::abs(oldRate - rate) > 0.5 && onSampleRateChanged) notifier->triggerAsyncUpdate();
}

void DawEngine::setNonRealtime(bool offline) {
    offlineMode = offline;
    for (auto& p : allProcessors(*std::atomic_load(&current))) p->setNonRealtime(offline);
}

void DawEngine::renderOffline(juce::AudioBuffer<float>& out, int n) {
    auto s = std::atomic_load(&current);
    float* ptrs[2] = {out.getWritePointer(0), out.getWritePointer(out.getNumChannels() > 1 ? 1 : 0)};
    process(*s, nullptr, 0, ptrs, out.getNumChannels() > 1 ? 2 : 1, n);
}

void DawEngine::audioDeviceIOCallbackWithContext(const float* const* in, int numIn, float* const* out, int numOut, int n,
                                                 const juce::AudioIODeviceCallbackContext&) {
    juce::ScopedNoDenormals noDenormals;
    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    auto s = std::atomic_load(&current);
    if (n > trackBuf.getNumSamples()) {  // host exceeded the announced block size: process in chunks
        for (int done = 0; done < n;) {
            const int len = std::min(trackBuf.getNumSamples(), n - done);
            const float* inP[64]{};
            float* outP[64]{};
            for (int c = 0; c < std::min(numIn, 64); ++c) inP[c] = in[c] ? in[c] + done : nullptr;
            for (int c = 0; c < std::min(numOut, 64); ++c) outP[c] = out[c] + done;
            process(*s, inP, std::min(numIn, 64), outP, std::min(numOut, 64), len);
            done += len;
        }
    } else {
        process(*s, in, numIn, out, numOut, n);
    }
    ++blocksDone;
    const double budget = 1000.0 * n / sr.load();
    cpu = static_cast<float>((juce::Time::getMillisecondCounterHiRes() - t0) / budget);
}

void DawEngine::process(const Snapshot& s, const float* const* in, int numIn, float* const* out, int numOut, int n) {
    for (int c = 0; c < numOut; ++c) if (out[c]) juce::FloatVectorOperations::clear(out[c], n);
    liveMidi.clear();
    midiCollector.removeNextBlockOfMessages(liveMidi, n);

    auto allOff = [&] {
        for (const auto& t : s.tracks) t.rt->needAllOff = true;
    };
    if (stopRequested.exchange(false)) { playing = false; allOff(); }
    const int64_t target = locateTo.exchange(-1);
    if (target >= 0) { pos = target; allOff(); }
    const bool rolling = playing.load();
    if (wasRolling.load() && !rolling) allOff();
    wasRolling = rolling;

    const double spb = sr.load() * 60.0 / s.bpm;
    int64_t p0 = pos.load();
    if (rolling && recording.load() && recStart.load() < 0) recStart = p0;
    mixBuf.clear(0, 0, n);
    mixBuf.clear(1, 0, n);
    if (rolling) {
        const bool loop = s.loop && !recording.load() && s.loopEnd > s.loopStart;
        const auto loopS = static_cast<int64_t>(s.loopStart * spb), loopE = static_cast<int64_t>(s.loopEnd * spb);
        if (loop && p0 >= loopE) { p0 = loopS; allOff(); }
        if (loop && p0 < loopE && p0 + n > loopE) {
            const int len1 = static_cast<int>(loopE - p0);
            if (len1 > 0) renderSegment(s, p0, len1, true, in, numIn, 0, liveMidi, mixBuf, 0);
            allOff();
            renderSegment(s, loopS, n - len1, true, in, numIn, len1, liveMidi, mixBuf, len1);
            pos = loopS + (n - len1);
        } else {
            renderSegment(s, p0, n, true, in, numIn, 0, liveMidi, mixBuf, 0);
            pos = p0 + n;
        }
    } else {
        renderSegment(s, p0, n, false, in, numIn, 0, liveMidi, mixBuf, 0);
    }
    if (numOut >= 2) {
        juce::FloatVectorOperations::copy(out[0], mixBuf.getReadPointer(0), n);
        juce::FloatVectorOperations::copy(out[1], mixBuf.getReadPointer(1), n);
    } else if (numOut == 1) {
        juce::FloatVectorOperations::copy(out[0], mixBuf.getReadPointer(0), n);
        juce::FloatVectorOperations::add(out[0], mixBuf.getReadPointer(1), n);
        juce::FloatVectorOperations::multiply(out[0], 0.5f, n);
    }
}

void DawEngine::setHeadPosition(const Snapshot& s, int64_t timeline, bool rolling) {
    const double spb = sr.load() * 60.0 / s.bpm;
    const double ppq = static_cast<double>(timeline) / spb;
    const double bar = s.num * 4.0 / s.den;
    headTime = timeline;
    headPpq = ppq;
    headBpm = s.bpm;
    headNum = s.num;
    headDen = s.den;
    headBarStart = std::floor(ppq / bar) * bar;
    headPlaying = rolling;
    headRecording = rolling && recording.load();
    headLooping = s.loop;
    headLoopStart = s.loopStart;
    headLoopEnd = s.loopEnd;
}

juce::Optional<juce::AudioPlayHead::PositionInfo> DawEngine::getPosition() const {
    PositionInfo info;
    info.setTimeInSamples(headTime.load());
    info.setTimeInSeconds(static_cast<double>(headTime.load()) / sr.load());
    info.setBpm(headBpm.load());
    info.setTimeSignature(TimeSignature{headNum.load(), headDen.load()});
    info.setPpqPosition(headPpq.load());
    info.setPpqPositionOfLastBarStart(headBarStart.load());
    info.setIsPlaying(headPlaying.load());
    info.setIsRecording(headRecording.load());
    info.setIsLooping(headLooping.load());
    info.setLoopPoints(LoopPoints{headLoopStart.load(), headLoopEnd.load()});
    return info;
}

void DawEngine::runProcessor(juce::AudioProcessor& p, juce::AudioBuffer<float>& audio, int len, juce::MidiBuffer& midi, bool clearInput) {
    const int numCh = juce::jlimit(2, kMaxChannels, std::max(p.getTotalNumInputChannels(), p.getTotalNumOutputChannels()));
    for (int c = clearInput ? 0 : 2; c < numCh; ++c) audio.clear(c, 0, len);
    juce::AudioBuffer<float> view(audio.getArrayOfWritePointers(), numCh, len);
    const juce::ScopedLock sl(p.getCallbackLock());
    if (p.isSuspended()) { view.clear(); return; }
    p.processBlock(view, midi);
    if (p.getTotalNumOutputChannels() == 1) audio.copyFrom(1, 0, audio, 0, 0, len);
}

void DawEngine::clipMidi(const Snapshot::T& t, double b0, double b1, double spb, juce::MidiBuffer& midi) {
    auto offset = [&](double beat) { return juce::jlimit(0, std::max(0, static_cast<int>((b1 - b0) * spb) - 1), static_cast<int>((beat - b0) * spb)); };
    for (const auto& c : t.clips) {
        if (c->kind != Clip::Kind::Midi || c->end() <= b0 || c->start >= b1) continue;
        // Note-offs first so a repeated note retriggers cleanly.
        for (const auto& nt : c->notes) {
            if (nt.start >= c->length) continue;
            const double e = c->start + std::min(nt.start + nt.length, c->length);
            if (e >= b0 && e < b1 && t.rt->held[static_cast<size_t>(nt.note)]) {
                midi.addEvent(juce::MidiMessage::noteOff(nt.channel, nt.note), offset(e));
                t.rt->held[static_cast<size_t>(nt.note)] = false;
            }
        }
        for (const auto& nt : c->notes) {
            if (nt.start >= c->length) continue;
            const double st = c->start + nt.start;
            if (st >= b0 && st < b1) {
                midi.addEvent(juce::MidiMessage::noteOn(nt.channel, nt.note, static_cast<juce::uint8>(juce::jlimit(1, 127, nt.velocity))), offset(st));
                t.rt->held[static_cast<size_t>(nt.note)] = true;
            }
        }
    }
}

void DawEngine::clipAudio(const Snapshot::T& t, int64_t timeline, int len, double spb, juce::AudioBuffer<float>& buf) {
    const double rate = sr.load();
    for (const auto& c : t.clips) {
        if (c->kind != Clip::Kind::Audio || !c->audio) continue;
        const auto& a = c->audio->audio;
        const auto cs = static_cast<int64_t>(std::llround(c->start * spb));
        const auto clen = static_cast<int64_t>(c->lengthSec * rate);
        const auto off = static_cast<int64_t>(c->offsetSec * rate);
        const int64_t from = std::max(timeline, cs), to = std::min(timeline + len, cs + clen);
        if (from >= to) continue;
        const float g = dbToGain(c->gainDb);
        const float* L = a.getReadPointer(0);
        const float* R = a.getReadPointer(a.getNumChannels() > 1 ? 1 : 0);
        float* oL = buf.getWritePointer(0);
        float* oR = buf.getWritePointer(1);
        for (int64_t x = from; x < to; ++x) {
            const int64_t src = x - cs + off;
            if (src < 0 || src >= a.getNumSamples()) continue;
            const int64_t edge = std::min(x - cs, cs + clen - x);  // short fades at the clip edges
            const float fade = edge < 64 ? static_cast<float>(edge) / 64.0f : 1.0f;
            const auto i = static_cast<int>(x - timeline);
            oL[i] += L[src] * g * fade;
            oR[i] += R[src] * g * fade;
        }
    }
}

void DawEngine::metronome(const Snapshot& s, int64_t timeline, int len, double spb, juce::AudioBuffer<float>& buf) {
    const double unit = 4.0 / s.den;  // beat length in quarter notes
    const double b0 = static_cast<double>(timeline) / spb;
    double k = std::ceil(b0 / unit - 1e-9);
    int64_t next = static_cast<int64_t>(std::llround(k * unit * spb)) - timeline;
    const double rate = sr.load();
    for (int i = 0; i < len; ++i) {
        if (i == next) {
            const bool accent = static_cast<int64_t>(std::llround(k)) % s.num == 0;
            clickInc = static_cast<float>(2.0 * juce::MathConstants<double>::pi * (accent ? 1600.0 : 1050.0) / rate);
            clickAmp = accent ? 0.45f : 0.3f;
            clickDecay = static_cast<float>(std::exp(-1.0 / (rate * 0.018)));
            clickPhase = 0;
            k += 1;
            next = static_cast<int64_t>(std::llround(k * unit * spb)) - timeline;
        }
        if (clickAmp > 1e-4f) {
            const float y = std::sin(clickPhase) * clickAmp;
            clickPhase += clickInc;
            clickAmp *= clickDecay;
            buf.addSample(0, i, y);
            buf.addSample(1, i, y);
        }
    }
}

void DawEngine::renderSegment(const Snapshot& s, int64_t timeline, int len, bool rolling, const float* const* in, int numIn, int inOffset,
                              const juce::MidiBuffer& live, juce::AudioBuffer<float>& dest, int destOffset) {
    setHeadPosition(s, timeline, rolling);
    const double spb = sr.load() * 60.0 / s.bpm;
    const double b0 = static_cast<double>(timeline) / spb, b1 = static_cast<double>(timeline + len) / spb;
    auto inputPtr = [&](int ch) -> const float* {
        if (in && ch >= 0 && ch < numIn && in[ch]) return in[ch] + inOffset;
        return zeros.getReadPointer(0);
    };

    // Recording: armed audio inputs to disk, incoming MIDI to the record FIFO.
    const bool rec = rolling && recording.load();
    if (rec) {
        if (auto tk = std::atomic_load(&takes)) {
            for (auto& take : *tk) {
                const float* ptrs[2] = {inputPtr(take->input), inputPtr(take->channels > 1 ? take->input + 1 : take->input)};
                take->writer->write(ptrs, len);
            }
        }
        if (recMidi.load()) {
            for (const auto m : live) {
                if (m.samplePosition < inOffset || m.samplePosition >= inOffset + len) continue;
                const auto msg = m.getMessage();
                if (!msg.isNoteOnOrOff()) continue;
                const auto scope = midiFifo.write(1);
                if (scope.blockSize1 > 0)
                    midiRing[static_cast<size_t>(scope.startIndex1)] = {static_cast<double>(timeline + (m.samplePosition - inOffset)) / spb, msg};
            }
        }
    }

    masterBuf.clear(0, 0, len);
    masterBuf.clear(1, 0, len);
    for (const auto& t : s.tracks) {
        auto& rt = *t.rt;
        trackMidi.clear();
        trackBuf.clear(0, 0, len);
        trackBuf.clear(1, 0, len);
        if (rt.needAllOff) {
            for (int nn = 0; nn < 128; ++nn)
                if (rt.held[static_cast<size_t>(nn)]) { trackMidi.addEvent(juce::MidiMessage::noteOff(1, nn), 0); rt.held[static_cast<size_t>(nn)] = false; }
            if (t.type != TrackType::Audio) trackMidi.addEvent(juce::MidiMessage::allNotesOff(1), 0);
            rt.needAllOff = false;
        }
        if (t.type == TrackType::Audio) {
            if (rolling) clipAudio(t, timeline, len, spb, trackBuf);
            if (t.monitor || (t.arm && rec)) {
                if (t.monitor) {
                    trackBuf.addFrom(0, 0, inputPtr(t.input), len);
                    trackBuf.addFrom(1, 0, inputPtr(t.stereo ? t.input + 1 : t.input), len);
                }
            }
        } else {
            if (rolling) clipMidi(t, b0, b1, spb, trackMidi);
            if (t.arm || t.monitor) trackMidi.addEvents(live, inOffset, len, -inOffset);
            if (t.type == TrackType::Drums && t.generator && t.generatorOn) {
                genMidi.clear();
                genMidi.addEvents(trackMidi, 0, len, 0);
                genBuf.clear(0, 0, len);
                genBuf.clear(1, 0, len);
                juce::AudioBuffer<float> view(genBuf.getArrayOfWritePointers(), 2, len);
                {
                    const juce::ScopedLock sl(t.generator->getCallbackLock());
                    t.generator->processBlock(view, genMidi);
                }
                trackMidi.swapWith(genMidi);
                if (!t.instrument.proc) {
                    trackBuf.copyFrom(0, 0, genBuf, 0, 0, len);
                    trackBuf.copyFrom(1, 0, genBuf, 1, 0, len);
                }
            }
            if (t.sendMidiOut && !offlineMode.load())
                if (auto* mo = midiOut.load())
                    mo->sendBlockOfMessages(trackMidi, juce::Time::getMillisecondCounterHiRes() + 1000.0 * destOffset / sr.load(), sr.load());
            if (t.instrument.proc && !t.instrument.bypass) runProcessor(*t.instrument.proc, trackBuf, len, trackMidi, true);
        }
        for (const auto& ins : t.inserts) {
            if (!ins.proc || ins.bypass) continue;
            trackMidi.clear();
            runProcessor(*ins.proc, trackBuf, len, trackMidi, false);
        }
        // Fader and pan (balance), ramped across the segment.
        const bool audible = !t.mute && (!s.anySolo || t.solo);
        const float tl = audible ? t.gain * (t.pan > 0 ? 1.0f - t.pan : 1.0f) : 0.0f;
        const float tr = audible ? t.gain * (t.pan < 0 ? 1.0f + t.pan : 1.0f) : 0.0f;
        trackBuf.applyGainRamp(0, 0, len, rt.gainL, tl);
        trackBuf.applyGainRamp(1, 0, len, rt.gainR, tr);
        rt.gainL = tl;
        rt.gainR = tr;
        rt.peakL = std::max(rt.peakL.load(), trackBuf.getMagnitude(0, 0, len));
        rt.peakR = std::max(rt.peakR.load(), trackBuf.getMagnitude(1, 0, len));
        masterBuf.addFrom(0, 0, trackBuf, 0, 0, len);
        masterBuf.addFrom(1, 0, trackBuf, 1, 0, len);
    }

    // Master: inserts, fader, meters, then the metronome (not affected by the master chain).
    if (!s.master.empty()) {
        trackBuf.copyFrom(0, 0, masterBuf, 0, 0, len);
        trackBuf.copyFrom(1, 0, masterBuf, 1, 0, len);
        for (const auto& ins : s.master) {
            if (!ins.proc || ins.bypass) continue;
            trackMidi.clear();
            runProcessor(*ins.proc, trackBuf, len, trackMidi, false);
        }
        masterBuf.copyFrom(0, 0, trackBuf, 0, 0, len);
        masterBuf.copyFrom(1, 0, trackBuf, 1, 0, len);
    }
    if (s.masterRt) {
        auto& m = *s.masterRt;
        masterBuf.applyGainRamp(0, 0, len, m.gainL, s.masterGain);
        masterBuf.applyGainRamp(1, 0, len, m.gainR, s.masterGain);
        m.gainL = m.gainR = s.masterGain;
        m.peakL = std::max(m.peakL.load(), masterBuf.getMagnitude(0, 0, len));
        m.peakR = std::max(m.peakR.load(), masterBuf.getMagnitude(1, 0, len));
    }
    if (rolling && s.metronome) metronome(s, timeline, len, spb, masterBuf);
    dest.addFrom(0, destOffset, masterBuf, 0, 0, len);
    dest.addFrom(1, destOffset, masterBuf, 1, 0, len);
}

bool DawEngine::startRecording(std::vector<std::unique_ptr<AudioTake>> list, bool midi) {
    if (recording.load()) return false;
    std::atomic_store(&takes, std::make_shared<std::vector<std::unique_ptr<AudioTake>>>(std::move(list)));
    midiFifo.reset();
    recMidi = midi;
    recStart = -1;
    recording = true;
    playing = true;
    return true;
}

DawEngine::RecordResult DawEngine::stopRecording() {
    RecordResult r;
    if (!recording.exchange(false)) return r;
    // Let the audio thread finish any block that started while recording.
    if (deviceRunning.load() && !offlineMode.load()) {
        const int start = blocksDone.load();
        for (int i = 0; i < 100 && blocksDone.load() < start + 2; ++i) juce::Thread::sleep(5);
    }
    auto tk = std::atomic_exchange(&takes, std::shared_ptr<std::vector<std::unique_ptr<AudioTake>>>());
    const double spb = sr.load() * 60.0 / std::atomic_load(&current)->bpm;
    const int64_t start = recStart.exchange(-1);
    r.startBeat = start < 0 ? 0.0 : std::max(0.0, static_cast<double>(start - latency) / spb);
    if (tk) {
        for (auto& t : *tk) {
            t->writer.reset();  // flushes and closes the file
            r.takes.push_back(std::move(t));
        }
    }
    r.recordedMidi = recMidi.exchange(false);
    const auto scope = midiFifo.read(midiFifo.getNumReady());
    for (int i = 0; i < scope.blockSize1; ++i) r.midi.push_back(midiRing[static_cast<size_t>(scope.startIndex1 + i)]);
    for (int i = 0; i < scope.blockSize2; ++i) r.midi.push_back(midiRing[static_cast<size_t>(scope.startIndex2 + i)]);
    // A player hears the output late by the output latency and plays along with it.
    const double latBeats = outLatency / spb;
    for (auto& m : r.midi) m.beat = std::max(0.0, m.beat - latBeats);
    return r;
}

}  // namespace daw
