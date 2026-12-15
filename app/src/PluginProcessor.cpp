#include "PluginProcessor.h"

#include "PluginEditor.h"

using namespace mdm;

namespace {
struct ParamDef {
    const char* id;
    const char* name;
    double& (*field)(GenerationSettings&);
};
const ParamDef kParams[] = {
    {"intensity", "Intensity", [](GenerationSettings& s) -> double& { return s.controls.intensity; }},
    {"complexity", "Groove Complexity", [](GenerationSettings& s) -> double& { return s.controls.grooveComplexity; }},
    {"difficulty", "Technical Difficulty", [](GenerationSettings& s) -> double& { return s.controls.technicalDifficulty; }},
    {"doubleBass", "Double Bass", [](GenerationSettings& s) -> double& { return s.controls.doubleBass; }},
    {"blast", "Blast Beats", [](GenerationSettings& s) -> double& { return s.controls.blast; }},
    {"snare", "Snare Complexity", [](GenerationSettings& s) -> double& { return s.controls.snareComplexity; }},
    {"cymbals", "Cymbal Activity", [](GenerationSettings& s) -> double& { return s.controls.cymbalActivity; }},
    {"toms", "Tom Activity", [](GenerationSettings& s) -> double& { return s.controls.tomActivity; }},
    {"fillFrequency", "Fill Frequency", [](GenerationSettings& s) -> double& { return s.controls.fillFrequency; }},
    {"fillLength", "Fill Length", [](GenerationSettings& s) -> double& { return s.controls.fillLength; }},
    {"fillIntensity", "Fill Intensity", [](GenerationSettings& s) -> double& { return s.controls.fillIntensity; }},
    {"fillComplexity", "Fill Complexity", [](GenerationSettings& s) -> double& { return s.controls.fillComplexity; }},
    {"humanize", "Humanization", [](GenerationSettings& s) -> double& { return s.humanize.amount; }},
    {"tightness", "Tightness", [](GenerationSettings& s) -> double& { return s.humanize.tightness; }},
    {"velocityVariation", "Velocity Variation", [](GenerationSettings& s) -> double& { return s.humanize.velocityVariation; }},
    {"timingVariation", "Timing Variation", [](GenerationSettings& s) -> double& { return s.humanize.timingVariation; }},
};
}  // namespace

juce::AudioProcessorValueTreeState::ParameterLayout MetalidimProcessor::createLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    GenerationSettings def;
    for (const auto& p : kParams)
        l.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{p.id, 1}, p.name, 0.0f, 1.0f, static_cast<float>(p.field(def))));
    l.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"previewVolume", 1}, "Preview Kit Volume", 0.0f, 1.0f, 0.7f));
    return l;
}

MetalidimProcessor::MetalidimProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      params(*this, nullptr, "PARAMS", createLayout()) {
    state.onSettingsEdited = [this] { pushSettingsToParams(); };
    state.addChangeListener(this);
    rebuildPlayback();
    startTimerHz(15);
}

MetalidimProcessor::~MetalidimProcessor() {
    alive->store(false);
    kitLoader.removeAllJobs(true, 10000);
    stopTimer();
    state.removeChangeListener(this);
}

bool MetalidimProcessor::isBusesLayoutSupported(const BusesLayout& l) const {
    const auto out = l.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void MetalidimProcessor::prepareToPlay(double sr, int maxBlock) {
    sampleRate = sr;
    synth.prepare(sr, juce::jmax(1, maxBlock));
    sampler.prepare(sr);
    mixer.prepare(sr, juce::jmax(1, maxBlock));
    lastEnd = -1;
}

void MetalidimProcessor::rebuildPlayback() {
    std::array<bool, kArticulationCount> audible{};
    for (int i = 0; i < kArticulationCount; ++i) audible[static_cast<size_t>(i)] = state.isAudible(static_cast<Articulation>(i));
    auto pd = buildPlayback(state.song, state.map, audible, state.selectedSection);
    std::atomic_store(&playback, pd);
}

void MetalidimProcessor::play(Tick from) {
    pendingStart = std::max<Tick>(0, from);
    internalPlaying = true;
}

void MetalidimProcessor::audition(Articulation a, int velocity) {
    const auto scope = auditionFifo.write(1);
    if (scope.blockSize1 > 0) auditionQueue[static_cast<size_t>(scope.startIndex1)] = {static_cast<int>(a), velocity};
}

void MetalidimProcessor::previewTrigger(Articulation a, int velocity, int offset) {
    if (useSampleKit.load() && sampler.canPlay(a)) sampler.trigger(a, velocity, offset);
    else if (!useSampleKit.load() || fillGapsWithSynth.load()) synth.trigger(a, velocity, offset);
    else sampler.trigger(a, velocity, offset);  // still lets chokes reach sampled cymbals
}

void MetalidimProcessor::loadSampleKit(const SampleKitDef& def, const juce::File& file) {
    kitDef = def;
    kitFile = file;
    const int gen = ++kitGeneration;
    kitStatus = "Loading " + juce::String(def.name) + "...";
    if (onKitLoaded) onKitLoaded();
    auto flag = alive;
    auto previous = sampler.kit();
    kitLoader.addJob([this, def, gen, flag, previous] {
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        auto loaded = loadKit(def, formats, previous);
        juce::MessageManager::callAsync([this, loaded, gen, flag] {
            if (!flag->load() || gen != kitGeneration) return;  // processor gone or a newer load started
            sampler.setKit(loaded);
            const int samples = loaded->def.sampleCount() - loaded->missing.size();
            kitStatus = juce::String(loaded->def.name) + ": " + juce::String(samples) + " samples, " +
                        juce::String(static_cast<double>(loaded->bytes) / 1048576.0, 1) + " MB";
            if (!loaded->missing.isEmpty()) kitStatus << " (" << loaded->missing.size() << " missing)";
            if (onKitLoaded) onKitLoaded();
        });
    });
}

void MetalidimProcessor::clearSampleKit() {
    kitDef = SampleKitDef{};
    kitFile = juce::File();
    ++kitGeneration;
    sampler.setKit(nullptr);
    useSampleKit = false;
    kitStatus = "Built-in kit";
    if (onKitLoaded) onKitLoaded();
}

void MetalidimProcessor::stop() {
    internalPlaying = false;
    pendingStop = true;
}

void MetalidimProcessor::pushSettingsToParams() {
    pushingParams = true;
    for (const auto& p : kParams) {
        if (auto* param = params.getParameter(p.id)) {
            const float v = static_cast<float>(p.field(state.song.settings));
            if (std::abs(param->getValue() - v) > 1e-4f) param->setValueNotifyingHost(v);
        }
    }
    pushingParams = false;
}

bool MetalidimProcessor::pullParamsIntoSettings() {
    bool changed = false;
    for (const auto& p : kParams) {
        if (auto* raw = params.getRawParameterValue(p.id)) {
            double& f = p.field(state.song.settings);
            const double v = raw->load();
            if (std::abs(f - v) > 1e-4) { f = v; changed = true; }
        }
    }
    return changed;
}

void MetalidimProcessor::timerCallback() {
    sampler.takeRetired();  // old sample kits are freed here, not on the audio thread
    bool changed = false;
    if (!pushingParams && pullParamsIntoSettings()) changed = true;  // host automation
    // Follow the host's tempo and meter so physical limits and humanization match the DAW.
    if (!isStandalone() && syncTempoFromHost.load()) {
        const double bpm = hostBpm.load();
        if (bpm > 20 && std::abs(state.song.settings.bpm - bpm) > 0.01) { state.song.settings.bpm = bpm; changed = true; }
        const int n = hostNum.load(), d = hostDen.load();
        if (n > 0 && d > 0 && (state.song.settings.timeSig.num != n || state.song.settings.timeSig.den != d) &&
            (d == 2 || d == 4 || d == 8 || d == 16)) {
            state.song.settings.timeSig = {n, d};
            changed = true;
        }
    }
    if (changed) state.sendChangeMessage();
}

void MetalidimProcessor::allNotesOff(juce::MidiBuffer& out, int pos) {
    const int ch = std::clamp(std::atomic_load(&playback)->channel, 1, 16);
    for (int n = 0; n < 128; ++n) {
        if (activeNotes[static_cast<size_t>(n)] > 0 && midiOut.load()) out.addEvent(juce::MidiMessage::noteOff(ch, n), pos);
        activeNotes[static_cast<size_t>(n)] = 0;
    }
}

void MetalidimProcessor::emitRange(const PlaybackData& pd, Tick a, Tick b, int s0, int span, juce::MidiBuffer& out) {
    if (b <= a) return;
    const int ch = std::clamp(pd.channel, 1, 16);
    for (size_t i = pd.firstEventAtOrAfter(a); i < pd.events.size() && pd.events[i].tick < b; ++i) {
        const auto& e = pd.events[i];
        const int pos = s0 + static_cast<int>(static_cast<double>(e.tick - a) / static_cast<double>(b - a) * span);
        const int clamped = juce::jlimit(s0, s0 + juce::jmax(0, span - 1), pos);
        auto& cnt = activeNotes[static_cast<size_t>(e.note)];
        if (e.velocity > 0) {
            if (midiOut.load()) out.addEvent(juce::MidiMessage::noteOn(ch, e.note, static_cast<juce::uint8>(e.velocity)), clamped);
            if (previewKit.load()) previewTrigger(e.art, e.velocity, clamped);
            ++cnt;
        } else if (cnt > 0) {
            if (midiOut.load()) out.addEvent(juce::MidiMessage::noteOff(ch, e.note), clamped);
            --cnt;
        }
    }
}

void MetalidimProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    sampler.beginBlock();
    buffer.clear();
    juce::MidiBuffer out;
    auto pd = std::atomic_load(&playback);

    // Host position.
    bool hostRolling = false;
    double hostPpq = 0, bpm = 0;
    if (auto* ph = getPlayHead()) {
        if (auto pos = ph->getPosition()) {
            if (auto b = pos->getBpm()) { bpm = *b; hostBpm = *b; }
            if (auto ts = pos->getTimeSignature()) { hostNum = ts->numerator; hostDen = ts->denominator; }
            hostRolling = pos->getIsPlaying();
            if (auto p = pos->getPpqPosition()) hostPpq = *p;
            else hostRolling = false;
        }
    }
    hostPlaying = hostRolling;

    if (pendingStop.exchange(false)) { allNotesOff(out, 0); synth.reset(); sampler.reset(); mixer.reset(); lastEnd = -1; }
    const int64_t start = pendingStart.exchange(-1);
    if (start >= 0) { allNotesOff(out, 0); internalPos = static_cast<double>(start); lastEnd = -1; }

    const bool useHost = followHost.load() && hostRolling && !isStandalone();
    const bool rolling = useHost || internalPlaying.load();
    if (!rolling) {
        if (wasPlaying) { allNotesOff(out, 0); lastEnd = -1; }
        wasPlaying = false;
        playheadTick = internalPlaying ? static_cast<Tick>(internalPos) : playheadTick.load();
    } else if (pd && pd->length > 0) {
        const bool loop = loopSelection.load() && pd->loopEnd > pd->loopStart;
        Tick a, b;
        if (useHost) {
            const double tickPerSample = (bpm > 0 ? bpm : 120) / 60.0 * kPPQ / sampleRate;
            a = static_cast<Tick>(std::floor(hostPpq * kPPQ));
            b = static_cast<Tick>(std::floor(hostPpq * kPPQ + tickPerSample * n));
            if (loop) {
                // Map the host timeline onto the looped section.
                const Tick len = pd->loopEnd - pd->loopStart;
                const Tick off = ((a % len) + len) % len;
                const Tick span = b - a;
                a = pd->loopStart + off;
                b = a + span;
            }
        } else {
            a = static_cast<Tick>(std::floor(internalPos));
            internalPos += pd->ticksForSeconds(a, n / sampleRate);
            b = static_cast<Tick>(std::floor(internalPos));
        }
        if (lastEnd >= 0 && (a < lastEnd - 2 || a > lastEnd + kPPQ / 4)) allNotesOff(out, 0);  // locate / loop jump
        const Tick end = loop ? pd->loopEnd : pd->length + kPPQ;
        if (b > end && (loop || !useHost)) {
            const int split = static_cast<int>(static_cast<double>(end - a) / static_cast<double>(b - a) * n);
            emitRange(*pd, a, end, 0, split, out);
            allNotesOff(out, juce::jlimit(0, n - 1, split));
            if (loop) {
                const Tick wrapB = pd->loopStart + (b - end);
                emitRange(*pd, pd->loopStart, wrapB, split, n - split, out);
                b = wrapB;
            } else {
                internalPlaying = false;  // end of song
            }
        } else {
            emitRange(*pd, a, b, 0, n, out);
        }
        if (!useHost && b < static_cast<Tick>(std::floor(internalPos))) internalPos = static_cast<double>(b);  // loop wrapped
        lastEnd = b;
        playheadTick = b;
        wasPlaying = true;
    }

    // Auditioned notes from the editor (mapping editor test buttons, drum grid clicks).
    {
        const int ch = pd ? std::clamp(pd->channel, 1, 16) : 10;
        const auto scope = auditionFifo.read(auditionFifo.getNumReady());
        auto handle = [&](int first, int count) {
            for (int k = 0; k < count; ++k) {
                const auto [ai, vel] = auditionQueue[static_cast<size_t>(first + k)];
                const auto art = static_cast<Articulation>(ai);
                const int note = pd ? pd->noteOf[static_cast<size_t>(ai)] : -1;
                if (note >= 0 && midiOut.load()) {
                    out.addEvent(juce::MidiMessage::noteOn(ch, note, static_cast<juce::uint8>(vel)), 0);
                    auditionOff[static_cast<size_t>(note)] = static_cast<int>(sampleRate * 0.1);
                }
                previewTrigger(art, vel, 0);
            }
        };
        handle(scope.startIndex1, scope.blockSize1);
        handle(scope.startIndex2, scope.blockSize2);
        for (int note = 0; note < 128; ++note) {
            auto& left = auditionOff[static_cast<size_t>(note)];
            if (left <= 0) continue;
            left -= n;
            if (left <= 0) { out.addEvent(juce::MidiMessage::noteOff(ch, note), n - 1); left = 0; }
        }
    }

    // Pass incoming MIDI through (e.g. to audition the mapped drum library from a keyboard).
    for (const auto m : midi) {
        out.addEvent(m.getMessage(), m.samplePosition);
        const auto msg = m.getMessage();
        if (msg.isNoteOn() && previewKit.load()) {
            const int ai = pd ? pd->articulationOf[static_cast<size_t>(msg.getNoteNumber())] : -1;
            if (ai >= 0) previewTrigger(static_cast<Articulation>(ai), msg.getVelocity(), m.samplePosition);
        }
    }
    midi.swapWith(out);
    if (previewKit.load()) {
        const float vol = params.getRawParameterValue("previewVolume")->load();
        synth.gain = vol;
        sampler.gain = vol;
        mixer.beginBlock(n);
        synth.render(mixer, n);
        sampler.render(mixer, n);
        mixer.process(buffer, n);
        // Output safety: a smooth limiter so a full kit (plus room) can never clip the host.
        for (int c = 0; c < buffer.getNumChannels(); ++c) {
            float* d = buffer.getWritePointer(c);
            for (int k = 0; k < n; ++k) {
                const float x = d[k];
                const float ax = std::abs(x);
                // Linear up to -3 dBFS, then a soft knee approaching 1.0.
                if (ax > 0.707f) d[k] = std::copysign(0.707f + 0.293f * std::tanh((ax - 0.707f) / 0.293f), x);
            }
        }
    }
}

void MetalidimProcessor::setRoomReturn(float linear) {
    mixer.params[mix::Room].fader = linear <= 0.001f ? -60.0f : juce::jlimit(-60.0f, 12.0f, 20.0f * std::log10(linear));
}

float MetalidimProcessor::roomReturn() const { return mix::DrumMixer::dbToGain(mixer.params[mix::Room].fader.load()); }

juce::AudioProcessorEditor* MetalidimProcessor::createEditor() { return new MetalidimEditor(*this); }

void MetalidimProcessor::getStateInformation(juce::MemoryBlock& dest) {
    Json j = Json::object();
    j["format"] = "metalidim-plugin-state";
    j["version"] = 1;
    j["project"] = songToJson(state.song, state.map.isFactory ? nullptr : &state.map);
    j["mapId"] = state.map.id;
    j["selectedSection"] = state.selectedSection;
    j["loop"] = loopSelection.load();
    j["followHost"] = followHost.load();
    j["previewKit"] = previewKit.load();
    j["useSampleKit"] = useSampleKit.load();
    j["fillGaps"] = fillGapsWithSynth.load();
    j["mixer"] = mixer.toJson();
    if (hasSampleKit()) {
        j["sampleKit"] = kitDef.toJson();  // absolute paths: the samples stay where they are
        j["sampleKitFile"] = kitFile.getFullPathName().toStdString();
    }
    j["midiOut"] = midiOut.load();
    j["syncTempo"] = syncTempoFromHost.load();
    Json mute = Json::array(), solo = Json::array();
    for (int i = 0; i < kArticulationCount; ++i) {
        if (state.muted[static_cast<size_t>(i)]) mute.push(articulationId(static_cast<Articulation>(i)));
        if (state.soloed[static_cast<size_t>(i)]) solo.push(articulationId(static_cast<Articulation>(i)));
    }
    j["muted"] = mute;
    j["soloed"] = solo;
    if (auto xml = params.copyState().createXml()) j["params"] = xml->toString().toStdString();
    const auto text = j.dump(0);
    dest.replaceAll(text.data(), text.size());
}

void MetalidimProcessor::setStateInformation(const void* data, int size) {
    try {
        Json j = Json::parse(std::string(static_cast<const char*>(data), static_cast<size_t>(size)));
        if (j["format"].string() != "metalidim-plugin-state") return;
        DrumMap custom;
        bool hasCustom = false;
        state.song = songFromJson(j["project"], &custom, &hasCustom);
        if (hasCustom) state.map = custom;
        else for (const auto& m : state.availableMaps()) if (m.id == j["mapId"].string()) state.map = m;
        state.selectedSection = j["selectedSection"].integer(0);
        loopSelection = j["loop"].boolean(false);
        followHost = j["followHost"].boolean(true);
        previewKit = j["previewKit"].boolean(true);
        fillGapsWithSynth = j["fillGaps"].boolean(true);
        if (j.has("mixer")) mixer.fromJson(j["mixer"]);
        else { mixer.resetToDefaults(); if (j.has("room")) setRoomReturn(static_cast<float>(j["room"].number(0.18))); }  // older sessions
        if (j.has("sampleKit")) {
            loadSampleKit(SampleKitDef::fromJson(j["sampleKit"]), juce::File(juce::String(j["sampleKitFile"].string())));
            useSampleKit = j["useSampleKit"].boolean(false);
        } else {
            clearSampleKit();
        }
        midiOut = j["midiOut"].boolean(true);
        syncTempoFromHost = j["syncTempo"].boolean(true);
        state.muted.fill(false);
        state.soloed.fill(false);
        Articulation a;
        for (const auto& m : j["muted"].items()) if (articulationFromId(m.string(), a)) state.muted[static_cast<size_t>(a)] = true;
        for (const auto& m : j["soloed"].items()) if (articulationFromId(m.string(), a)) state.soloed[static_cast<size_t>(a)] = true;
        if (j["params"].isString())
            if (auto xml = juce::parseXML(juce::String(j["params"].string())))
                params.replaceState(juce::ValueTree::fromXml(*xml));
        state.undo.clearUndoHistory();
        state.dirty = false;
        rebuildPlayback();
        state.sendChangeMessage();
    } catch (const std::exception&) {
        // Corrupt state: keep the current song rather than crashing the host.
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MetalidimProcessor(); }
