#include "Session.h"

#include "../src/PluginProcessor.h"
#include "BuiltinInstruments.h"
#include "../src/Theme.h"
#include "metalidim/Midi.h"

namespace daw {

namespace {
const juce::uint32 kPalette[] = {0xffd61f2c, 0xff9b55ff, 0xffc9c9cf, 0xffa8182a, 0xff7d828c, 0xffe8577a, 0xff6a3fbf, 0xffb04050};

juce::String newId() { return juce::Uuid().toString().substring(0, 12); }

juce::var obj() { return juce::var(new juce::DynamicObject()); }
void set(juce::var& o, const juce::Identifier& k, const juce::var& v) { o.getDynamicObject()->setProperty(k, v); }
double num(const juce::var& o, const char* k, double def) { const auto& v = o[k]; return v.isVoid() ? def : static_cast<double>(v); }
bool flag(const juce::var& o, const char* k, bool def) { const auto& v = o[k]; return v.isVoid() ? def : static_cast<bool>(v); }

TrackType typeFromString(const juce::String& s) {
    if (s == "midi") return TrackType::Midi;
    if (s == "drums") return TrackType::Drums;
    return TrackType::Audio;
}
juce::String typeToString(TrackType t) { return t == TrackType::Midi ? "midi" : t == TrackType::Drums ? "drums" : "audio"; }
}  // namespace

Session::Session(PluginHost& h, juce::AudioDeviceManager* dm) : host(h), devices(dm) {
    audioFormats.registerBasicFormats();
    writerThread.startThread();
    engine.onSampleRateChanged = [this] { reloadAudioClips(); };
    newProject();
}

Session::~Session() {
    if (engine.isRecording()) engine.stopRecording();
    engine.midiOut = nullptr;
    if (midiOutput) midiOutput->stopBackgroundThread();
    writerThread.stopThread(2000);
    // Release processors on the message thread.
    project = {};
    undoStack.clear();
    redoStack.clear();
    engine.publish(std::make_shared<Snapshot>());
}

juce::File Session::defaultProjectsDir() {
    auto d = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("Metalidim Projects");
    d.createDirectory();
    return d;
}

juce::Colour Session::nextColour() {
    return juce::Colour(kPalette[project.tracks.size() % (sizeof(kPalette) / sizeof(kPalette[0]))]);
}

void Session::rebuildSnapshot() {
    auto s = std::make_shared<Snapshot>();
    s->bpm = juce::jlimit(20.0, 400.0, project.bpm);
    s->num = project.num;
    s->den = project.den;
    s->loop = project.loop;
    s->loopStart = project.loopStart;
    s->loopEnd = project.loopEnd;
    s->metronome = project.metronome;
    s->click = project.click;
    s->masterGain = dbToGain(project.masterDb);
    s->masterRt = project.masterRuntime;
    for (const auto& t : project.tracks) {
        Snapshot::T n;
        n.id = t.id;
        n.type = t.type;
        n.gain = dbToGain(t.volumeDb);
        n.pan = t.pan;
        n.mute = t.mute;
        n.solo = t.solo;
        n.arm = t.arm;
        n.monitor = t.monitor;
        n.generatorOn = t.generatorOn;
        n.sendMidiOut = t.sendMidiOut;
        n.input = t.input;
        n.stereo = t.inputStereo;
        n.clips = t.clips;
        if (t.instrument && t.instrument->processor) n.instrument = {t.instrument->processor, t.instrument->bypass};
        for (const auto& i : t.inserts) if (i && i->processor) n.inserts.push_back({i->processor, i->bypass});
        n.generator = t.generator;
        if (t.generator) t.generator->followHost = t.generatorOn;
        n.rt = t.runtime;
        s->anySolo = s->anySolo || t.solo;
        s->tracks.push_back(std::move(n));
    }
    for (const auto& i : project.masterInserts) if (i && i->processor) s->master.push_back({i->processor, i->bypass});
    engine.publish(std::move(s));
}

void Session::changed(bool markDirty) {
    if (markDirty) dirty = true;
    rebuildSnapshot();
    sendChangeMessage();
}

Session::State Session::capture() const {
    return {project.tracks, project.masterInserts, project.bpm, project.num, project.den, project.loop, project.loopStart, project.loopEnd};
}

void Session::restore(const State& s) {
    project.tracks = s.tracks;
    project.masterInserts = s.master;
    project.bpm = s.bpm;
    project.num = s.num;
    project.den = s.den;
    project.loop = s.loop;
    project.loopStart = s.ls;
    project.loopEnd = s.le;
    for (auto& t : project.tracks) t.runtime->needAllOff = true;
    if (selectedTrack >= static_cast<int>(project.tracks.size())) selectedTrack = static_cast<int>(project.tracks.size()) - 1;
}

void Session::checkpoint(const juce::String& what) {
    undoStack.emplace_back(what, capture());
    if (undoStack.size() > 100) undoStack.erase(undoStack.begin());
    redoStack.clear();
}

void Session::undo() {
    if (undoStack.empty()) return;
    redoStack.emplace_back(undoStack.back().first, capture());
    restore(undoStack.back().second);
    undoStack.pop_back();
    changed();
}

void Session::redo() {
    if (redoStack.empty()) return;
    undoStack.emplace_back(redoStack.back().first, capture());
    restore(redoStack.back().second);
    redoStack.pop_back();
    changed();
}

// ---------------------------------------------------------------- devices

std::shared_ptr<Device> Session::makeDevice(const juce::String& builtinId, const juce::PluginDescription& desc, juce::String& error) {
    auto d = host.create(builtinId, desc, engine.sampleRate(), engine.blockSize(), error);
    if (!d) return nullptr;
    d->processor->setPlayHead(&engine);
    engine.prepareProcessor(*d->processor);
    return d;
}

std::shared_ptr<MetalidimProcessor> Session::makeGenerator() {
    auto g = std::make_shared<MetalidimProcessor>();
    g->setPlayHead(&engine);
    g->followHost = true;
    g->syncTempoFromHost = true;
    engine.prepareProcessor(*g);
    return g;
}

bool Session::setInstrument(int ti, const juce::String& builtinId, const juce::PluginDescription& desc, juce::String& error) {
    auto* t = track(ti);
    if (!t || t->type == TrackType::Audio) { error = "Audio tracks have no instrument"; return false; }
    auto d = makeDevice(builtinId, desc, error);
    if (!d) return false;
    checkpoint("Set instrument");
    t->instrument = d;
    if (t->generator) t->generator->previewKit = false;  // the instrument plays the generated MIDI
    changed();
    return true;
}

void Session::clearInstrument(int ti) {
    auto* t = track(ti);
    if (!t || !t->instrument) return;
    checkpoint("Remove instrument");
    t->instrument.reset();
    if (t->generator) t->generator->previewKit = true;  // back to Metalidim's own kit
    changed();
}

std::vector<std::shared_ptr<Device>>* Session::insertsOf(int ti) {
    if (ti < 0) return &project.masterInserts;
    auto* t = track(ti);
    return t ? &t->inserts : nullptr;
}

bool Session::setInsert(int ti, int slot, const juce::String& builtinId, const juce::PluginDescription& desc, juce::String& error) {
    auto* list = insertsOf(ti);
    if (!list || slot < 0 || slot >= kMaxInserts) { error = "No such insert slot"; return false; }
    auto d = makeDevice(builtinId, desc, error);
    if (!d) return false;
    checkpoint("Insert " + d->name);
    if (slot < static_cast<int>(list->size())) (*list)[static_cast<size_t>(slot)] = d;
    else list->push_back(d);
    changed();
    return true;
}

void Session::removeInsert(int ti, int slot) {
    auto* list = insertsOf(ti);
    if (!list || slot < 0 || slot >= static_cast<int>(list->size())) return;
    checkpoint("Remove insert");
    list->erase(list->begin() + slot);
    changed();
}

void Session::setBypass(int ti, int slot, bool b) {
    auto* list = insertsOf(ti);
    if (!list || slot < 0 || slot >= static_cast<int>(list->size())) return;
    (*list)[static_cast<size_t>(slot)]->bypass = b;
    changed();
}

// ---------------------------------------------------------------- tracks

int Session::addTrack(TrackType type, const juce::String& name) {
    checkpoint("Add track");
    Track t;
    t.id = newId();
    t.type = type;
    t.colour = nextColour();
    int count = 1;
    for (const auto& x : project.tracks) if (x.type == type) ++count;
    t.name = name.isNotEmpty() ? name : (type == TrackType::Drums ? "Drums " : type == TrackType::Midi ? "MIDI " : "Audio ") + juce::String(count);
    if (type == TrackType::Drums) {
        t.generator = makeGenerator();
        t.generator->state.generateNewSong(180);
        t.generator->rebuildPlayback();
    }
    if (type == TrackType::Midi) {
        juce::String err;
        t.instrument = makeDevice("synth", {}, err);
    }
    project.tracks.push_back(std::move(t));
    selectedTrack = static_cast<int>(project.tracks.size()) - 1;
    changed();
    return selectedTrack;
}

void Session::deleteTrack(int i) {
    if (!track(i)) return;
    checkpoint("Delete track");
    project.tracks.erase(project.tracks.begin() + i);
    selectedTrack = std::min(selectedTrack, static_cast<int>(project.tracks.size()) - 1);
    changed();
}

void Session::moveTrack(int from, int to) {
    if (!track(from) || !track(to) || from == to) return;
    checkpoint("Move track");
    auto t = project.tracks[static_cast<size_t>(from)];
    project.tracks.erase(project.tracks.begin() + from);
    project.tracks.insert(project.tracks.begin() + to, t);
    selectedTrack = to;
    changed();
}

int Session::indexOf(const juce::String& id) const {
    for (size_t i = 0; i < project.tracks.size(); ++i) if (project.tracks[i].id == id) return static_cast<int>(i);
    return -1;
}

// ---------------------------------------------------------------- clips

std::shared_ptr<const AudioData> Session::loadAudio(const juce::File& f, juce::String& error) {
    std::unique_ptr<juce::AudioFormatReader> reader(audioFormats.createReaderFor(f));
    if (!reader) { error = "Cannot read audio file " + f.getFileName(); return nullptr; }
    if (reader->lengthInSamples > static_cast<juce::int64>(reader->sampleRate * 60 * 60)) { error = f.getFileName() + " is longer than one hour"; return nullptr; }
    const int len = static_cast<int>(reader->lengthInSamples);
    const int ch = static_cast<int>(std::min<unsigned>(2, reader->numChannels));
    juce::AudioBuffer<float> raw(ch, len);
    reader->read(&raw, 0, len, 0, true, ch > 1);
    auto d = std::make_shared<AudioData>();
    d->fileSampleRate = reader->sampleRate;
    const double target = engine.sampleRate();
    d->sampleRate = target;
    if (std::abs(reader->sampleRate - target) < 0.5) {
        d->audio = std::move(raw);
    } else {
        const double ratio = reader->sampleRate / target;
        const int outLen = static_cast<int>(len / ratio);
        d->audio.setSize(ch, outLen);
        for (int c = 0; c < ch; ++c) {
            juce::LagrangeInterpolator li;
            li.process(ratio, raw.getReadPointer(c), d->audio.getWritePointer(c), outLen, len, 0);
        }
    }
    return d;
}

void Session::reloadAudioClips() {
    for (auto& t : project.tracks) {
        for (auto& c : t.clips) {
            if (c->kind != Clip::Kind::Audio) continue;
            juce::String err;
            auto copy = std::make_shared<Clip>(*c);
            copy->audio = loadAudio(c->file, err);
            c = copy;
        }
    }
    juce::String e;
    auto& m = project.click;
    if (m.accentFile != juce::File()) m.accentSample = loadAudio(m.accentFile, e);
    if (m.beatFile != juce::File()) m.beatSample = loadAudio(m.beatFile, e);
    changed(false);
}

bool Session::importAudio(int ti, const juce::File& f, double beat, juce::String& error) {
    auto* t = track(ti);
    if (!t || t->type != TrackType::Audio) { error = "Drop audio files on an audio track"; return false; }
    auto data = loadAudio(f, error);
    if (!data) return false;
    checkpoint("Import audio");
    auto c = std::make_shared<Clip>();
    c->kind = Clip::Kind::Audio;
    c->name = f.getFileNameWithoutExtension();
    c->file = f;
    c->start = std::max(0.0, beat);
    c->lengthSec = data->audio.getNumSamples() / data->sampleRate;
    c->length = c->lengthSec * project.bpm / 60.0;
    c->colour = t->colour;
    c->audio = data;
    t->clips.push_back(c);
    changed();
    return true;
}

bool Session::importMidi(int ti, const juce::File& f, double beat, juce::String& error) {
    auto* t = track(ti);
    if (!t || t->type == TrackType::Audio) { error = "Drop MIDI files on a MIDI or drum track"; return false; }
    juce::FileInputStream in(f);
    juce::MidiFile mf;
    if (!in.openedOk() || !mf.readFrom(in)) { error = "Cannot read MIDI file " + f.getFileName(); return false; }
    const int ppq = mf.getTimeFormat() > 0 ? mf.getTimeFormat() : 960;
    auto c = std::make_shared<Clip>();
    c->kind = Clip::Kind::Midi;
    c->name = f.getFileNameWithoutExtension();
    c->start = std::max(0.0, beat);
    c->colour = t->colour;
    double last = 0;
    for (int tr = 0; tr < mf.getNumTracks(); ++tr) {
        juce::MidiMessageSequence seq(*mf.getTrack(tr));
        seq.updateMatchedPairs();
        for (int i = 0; i < seq.getNumEvents(); ++i) {
            const auto* e = seq.getEventPointer(i);
            if (!e->message.isNoteOn()) continue;
            MidiNote n;
            n.start = e->message.getTimeStamp() / ppq;
            const double end = e->noteOffObject ? e->noteOffObject->message.getTimeStamp() / ppq : n.start + 0.25;
            n.length = std::max(1.0 / 64, end - n.start);
            n.note = e->message.getNoteNumber();
            n.velocity = e->message.getVelocity();
            n.channel = e->message.getChannel();
            c->notes.push_back(n);
            last = std::max(last, n.start + n.length);
        }
    }
    if (c->notes.empty()) { error = f.getFileName() + " has no notes"; return false; }
    const double bar = project.beatsPerBar();
    c->length = std::max(bar, std::ceil(last / bar - 1e-6) * bar);
    checkpoint("Import MIDI");
    t->clips.push_back(c);
    changed();
    return true;
}

int Session::addMidiClip(int ti, double beat, double len) {
    auto* t = track(ti);
    if (!t || t->type == TrackType::Audio) return -1;
    checkpoint("New MIDI clip");
    auto c = std::make_shared<Clip>();
    c->kind = Clip::Kind::Midi;
    c->name = t->name;
    c->start = std::max(0.0, beat);
    c->length = std::max(0.25, len);
    c->colour = t->colour;
    t->clips.push_back(c);
    changed();
    return static_cast<int>(t->clips.size()) - 1;
}

void Session::replaceClip(int ti, int index, const Clip& c) {
    auto* t = track(ti);
    if (!t || index < 0 || index >= static_cast<int>(t->clips.size())) return;
    t->clips[static_cast<size_t>(index)] = std::make_shared<Clip>(c);
    changed();
}

void Session::deleteClip(int ti, int index) {
    auto* t = track(ti);
    if (!t || index < 0 || index >= static_cast<int>(t->clips.size())) return;
    checkpoint("Delete clip");
    t->clips.erase(t->clips.begin() + index);
    t->runtime->needAllOff = true;
    changed();
}

int Session::convertGeneratorToMidi(int ti, juce::String& error) {
    auto* t = track(ti);
    if (!t || !t->generator) { error = "Select a drum track"; return -1; }
    auto& st = t->generator->state;
    if (st.song.sections.empty()) { error = "The drum generator has no song yet"; return -1; }
    mdm::MidiExportOptions opt;
    opt.format = 0;
    const auto bytes = mdm::exportMidi(st.song, st.map, opt);
    auto tmp = juce::File::createTempFile(".mid");
    tmp.replaceWithData(bytes.data(), bytes.size());
    const auto name = t->name + " (MIDI)";
    const auto instrument = t->instrument;
    const int ni = addTrack(TrackType::Midi, name);
    auto& nt = project.tracks[static_cast<size_t>(ni)];
    nt.instrument = instrument ? instrument : nt.instrument;
    if (!instrument) {
        juce::String err;
        nt.instrument = makeDevice("drumkit", {}, err);  // GM kit when the drum track used Metalidim's own sound
    }
    if (!importMidi(ni, tmp, 0, error)) { tmp.deleteFile(); return -1; }
    tmp.deleteFile();
    // Play one or the other: mute the generator track.
    if (auto* src = track(ti)) src->mute = true;
    changed();
    return ni;
}

juce::File Session::writeClipMidi(const Clip& c) const {
    juce::MidiMessageSequence seq;
    const int ppq = 960;
    for (const auto& n : c.notes) {
        if (n.start >= c.length) continue;
        seq.addEvent(juce::MidiMessage::noteOn(n.channel, n.note, static_cast<juce::uint8>(n.velocity)), n.start * ppq);
        seq.addEvent(juce::MidiMessage::noteOff(n.channel, n.note), std::min(n.start + n.length, c.length) * ppq);
    }
    seq.updateMatchedPairs();
    seq.addEvent(juce::MidiMessage::tempoMetaEvent(static_cast<int>(60000000.0 / project.bpm)), 0);
    juce::MidiFile mf;
    mf.setTicksPerQuarterNote(ppq);
    mf.addTrack(seq);
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("Metalidim Drag");
    dir.createDirectory();
    auto f = dir.getChildFile(juce::File::createLegalFileName(c.name.isEmpty() ? "Clip" : c.name) + ".mid");
    f.deleteFile();
    juce::FileOutputStream out(f);
    if (out.openedOk()) mf.writeTo(out);
    return f;
}

// ---------------------------------------------------------------- transport / recording

void Session::play() {
    if (engine.isPlaying()) return;
    const auto& m = project.click;
    if (m.countInOnPlay && m.countInBars > 0) {
        const double spb = engine.sampleRate() * 60.0 / project.bpm;
        engine.startCountIn(static_cast<int64_t>(m.countInBars * project.beatsPerBar() * spb));
    }
    engine.play();
}

bool Session::setClickSample(bool accent, const juce::File& f, juce::String& error) {
    std::shared_ptr<const AudioData> d;
    if (f != juce::File()) {
        d = loadAudio(f, error);
        if (!d) return false;
        if (d->audio.getNumSamples() > static_cast<int>(d->sampleRate * 2)) { error = "Click samples must be shorter than 2 seconds"; return false; }
    }
    (accent ? project.click.accentFile : project.click.beatFile) = f;
    (accent ? project.click.accentSample : project.click.beatSample) = d;
    changed();
    return true;
}

Clip* Session::clipAt(int ti, int index) {
    auto* t = track(ti);
    if (!t || index < 0 || index >= static_cast<int>(t->clips.size())) return nullptr;
    return const_cast<Clip*>(t->clips[static_cast<size_t>(index)].get());
}

int Session::insertClip(int ti, const Clip& c) {
    auto* t = track(ti);
    if (!t) return -1;
    t->clips.push_back(std::make_shared<Clip>(c));
    changed();
    return static_cast<int>(t->clips.size()) - 1;
}

bool Session::splitClip(int ti, int index, double beat, bool cp) {
    auto* t = track(ti);
    if (!t || index < 0 || index >= static_cast<int>(t->clips.size())) return false;
    const Clip c = *t->clips[static_cast<size_t>(index)];
    if (beat <= c.start + 1e-6 || beat >= c.end() - 1e-6) return false;
    if (cp) checkpoint("Split");
    Clip a = c, b = c;
    const double rel = beat - c.start;
    a.length = rel;
    b.start = beat;
    b.length = c.length - rel;
    if (c.kind == Clip::Kind::Audio) {
        const double sec = rel * 60.0 / project.bpm;
        a.lengthSec = sec;
        a.fadeOutSec = 0;
        b.offsetSec = c.offsetSec + sec;
        b.lengthSec = c.lengthSec - sec;
        b.fadeInSec = 0;
    } else {
        a.notes.clear();
        b.notes.clear();
        for (auto n : c.notes) {
            if (n.start < rel) { n.length = std::min(n.length, rel - n.start); a.notes.push_back(n); }
            else { n.start -= rel; b.notes.push_back(n); }
        }
    }
    t->clips[static_cast<size_t>(index)] = std::make_shared<Clip>(a);
    t->clips.insert(t->clips.begin() + index + 1, std::make_shared<Clip>(b));
    t->runtime->needAllOff = true;
    changed();
    return true;
}

int Session::splitAll(double beat, bool selectedOnly) {
    checkpoint("Split at playhead");
    int count = 0;
    for (int ti = 0; ti < static_cast<int>(project.tracks.size()); ++ti) {
        if (selectedOnly && ti != selectedTrack) continue;
        for (int ci = static_cast<int>(project.tracks[static_cast<size_t>(ti)].clips.size()) - 1; ci >= 0; --ci)
            if (splitClip(ti, ci, beat, false)) ++count;
    }
    if (count == 0) undoStack.pop_back();
    return count;
}

bool Session::glueClips(int ti, std::vector<int> idx, juce::String& error) {
    auto* t = track(ti);
    if (!t || idx.size() < 2) { error = "Select two or more clips on one track to glue"; return false; }
    std::sort(idx.begin(), idx.end(), [&](int a, int b) { return t->clips[static_cast<size_t>(a)]->start < t->clips[static_cast<size_t>(b)]->start; });
    Clip merged = *t->clips[static_cast<size_t>(idx[0])];
    for (size_t k = 1; k < idx.size(); ++k) {
        const auto& c = *t->clips[static_cast<size_t>(idx[k])];
        if (c.kind != merged.kind) { error = "Audio and MIDI clips cannot be glued together"; return false; }
        if (c.kind == Clip::Kind::Audio) {
            const bool contiguous = c.file == merged.file && std::abs(c.offsetSec - (merged.offsetSec + merged.lengthSec)) < 1e-3 &&
                                    std::abs(c.start - merged.end()) < 1e-3;
            if (!contiguous) { error = "Only touching pieces of the same audio recording can be glued (split pieces)"; return false; }
            merged.lengthSec += c.lengthSec;
            merged.length = merged.lengthSec * project.bpm / 60.0;
            merged.fadeOutSec = c.fadeOutSec;
        } else {
            const double shift = c.start - merged.start;
            for (auto n : c.notes) { n.start += shift; merged.notes.push_back(n); }
            merged.length = std::max(merged.end(), c.end()) - merged.start;
        }
    }
    checkpoint("Glue");
    std::sort(idx.rbegin(), idx.rend());
    for (int i : idx) t->clips.erase(t->clips.begin() + i);
    t->clips.push_back(std::make_shared<Clip>(merged));
    changed();
    return true;
}

bool Session::printGenerator(int ti, juce::String& error) {
    auto* t = track(ti);
    if (!t || !t->generator) { error = "Not a drum generator track"; return false; }
    const auto& song = t->generator->state.song;
    if (song.sections.empty()) { error = "The drum generator has no song yet"; return false; }
    mdm::MidiExportOptions opt;
    opt.format = 0;
    const auto bytes = mdm::exportMidi(song, t->generator->state.map, opt);
    juce::MemoryInputStream in(bytes.data(), bytes.size(), false);
    juce::MidiFile mf;
    if (!mf.readFrom(in)) { error = "Could not read the generated MIDI"; return false; }
    const int ppq = mf.getTimeFormat() > 0 ? mf.getTimeFormat() : 960;
    std::vector<MidiNote> all;
    for (int tr = 0; tr < mf.getNumTracks(); ++tr) {
        juce::MidiMessageSequence seq(*mf.getTrack(tr));
        seq.updateMatchedPairs();
        for (int i = 0; i < seq.getNumEvents(); ++i) {
            const auto* e = seq.getEventPointer(i);
            if (!e->message.isNoteOn()) continue;
            MidiNote n;
            n.start = e->message.getTimeStamp() / ppq;
            n.length = std::max(1.0 / 64, (e->noteOffObject ? e->noteOffObject->message.getTimeStamp() / ppq : n.start + 0.1) - n.start);
            n.note = e->message.getNoteNumber();
            n.velocity = e->message.getVelocity();
            n.channel = e->message.getChannel();
            all.push_back(n);
        }
    }
    checkpoint("Print drums to parts");
    for (size_t i = 0; i < song.sections.size(); ++i) {
        const double s0 = static_cast<double>(song.sectionStart(i)) / mdm::kPPQ;
        const double s1 = s0 + static_cast<double>(song.sectionLength(i)) / mdm::kPPQ;
        auto c = std::make_shared<Clip>();
        c->kind = Clip::Kind::Midi;
        const auto& sec = song.sections[i];
        c->name = sec.name.empty() ? juce::String(mdm::sectionTypeName(sec.type)) : juce::String(sec.name);
        c->start = s0;
        c->length = s1 - s0;
        c->colour = theme::forSection(static_cast<int>(sec.type));
        for (auto n : all)
            if (n.start >= s0 - 1e-9 && n.start < s1 - 1e-9) { n.start -= s0; c->notes.push_back(n); }
        t->clips.push_back(c);
    }
    t->generatorOn = false;
    t->runtime->needAllOff = true;
    changed();
    return true;
}

Clip Session::trimmed(const Clip& c, double a, double b, double bpm) {
    Clip x = c;
    const double s = std::max(a, c.start), e = std::min(b, c.end());
    x.start = s;
    x.length = std::max(0.0, e - s);
    if (c.kind == Clip::Kind::Audio) {
        x.offsetSec = c.offsetSec + (s - c.start) * 60.0 / bpm;
        x.lengthSec = x.length * 60.0 / bpm;
        if (s > c.start) x.fadeInSec = 0;
        if (e < c.end()) x.fadeOutSec = 0;
    } else {
        x.notes.clear();
        for (auto n : c.notes) {
            const double abs = c.start + n.start;
            if (abs < s - 1e-9 || abs >= e - 1e-9) continue;
            n.start = abs - s;
            n.length = std::min(n.length, e - abs);
            x.notes.push_back(n);
        }
    }
    return x;
}

void Session::splitRange(double a, double b, int first, int last) {
    checkpoint("Split range");
    for (int ti = std::max(0, first); ti <= last && ti < static_cast<int>(project.tracks.size()); ++ti)
        for (double at : {b, a})
            for (int ci = static_cast<int>(project.tracks[static_cast<size_t>(ti)].clips.size()) - 1; ci >= 0; --ci) splitClip(ti, ci, at, false);
    changed();
}

void Session::deleteRange(double a, double b, int first, int last) {
    splitRange(a, b, first, last);  // one undo step: reuse the checkpoint taken by splitRange
    for (int ti = std::max(0, first); ti <= last && ti < static_cast<int>(project.tracks.size()); ++ti) {
        auto& clips = project.tracks[static_cast<size_t>(ti)].clips;
        clips.erase(std::remove_if(clips.begin(), clips.end(), [&](const auto& c) { return c->start >= a - 1e-6 && c->end() <= b + 1e-6; }), clips.end());
        project.tracks[static_cast<size_t>(ti)].runtime->needAllOff = true;
    }
    if (!undoStack.empty()) undoStack.back().first = "Delete range";
    changed();
}

void Session::deleteTime(double a, double b) {
    deleteRange(a, b, 0, static_cast<int>(project.tracks.size()) - 1);
    for (auto& t : project.tracks)
        for (auto& c : t.clips)
            if (c->start >= b - 1e-6) { auto x = std::make_shared<Clip>(*c); x->start -= (b - a); c = x; }
    if (!undoStack.empty()) undoStack.back().first = "Delete time";
    changed();
}

void Session::quantize(int ti, int index, double grid, double strength) {
    auto* c = clipAt(ti, index);
    if (!c || c->kind != Clip::Kind::Midi || grid <= 0) return;
    Clip x = *c;
    for (auto& n : x.notes) {
        const double abs = x.start + n.start;
        const double target = std::round(abs / grid) * grid;
        n.start = std::max(0.0, n.start + (target - abs) * strength);
    }
    replaceClip(ti, index, x);
}

void Session::stop() {
    juce::String err;
    if (engine.isRecording()) toggleRecord(err);
    engine.stop();
    sendChangeMessage();
}

void Session::ensureFolder() {
    if (project.folder != juce::File() && project.folder.isDirectory()) return;
    auto base = defaultProjectsDir().getChildFile(juce::File::createLegalFileName(project.name) + " " +
                                                 juce::Time::getCurrentTime().formatted("%Y-%m-%d %H%M%S"));
    base.createDirectory();
    project.folder = base;
}

bool Session::toggleRecord(juce::String& error) {
    if (engine.isRecording()) {
        auto r = engine.stopRecording();
        checkpoint("Record");
        for (auto& take : r.takes) {
            const int ti = indexOf(take->trackId);
            auto* t = track(ti);
            if (!t) continue;
            juce::String err;
            auto data = loadAudio(take->file, err);
            if (!data || data->audio.getNumSamples() == 0) continue;
            auto c = std::make_shared<Clip>();
            c->kind = Clip::Kind::Audio;
            c->name = take->file.getFileNameWithoutExtension();
            c->file = take->file;
            c->start = r.startBeat;
            c->lengthSec = data->audio.getNumSamples() / data->sampleRate;
            c->length = c->lengthSec * project.bpm / 60.0;
            c->colour = t->colour;
            c->audio = data;
            t->clips.push_back(c);
        }
        if (r.recordedMidi && !r.midi.empty()) {
            std::vector<MidiNote> notes;
            std::array<int, 128> open{};
            open.fill(-1);
            double first = 1e18, last = 0;
            for (const auto& m : r.midi) {
                const int n = m.msg.getNoteNumber();
                if (m.msg.isNoteOn()) {
                    MidiNote note;
                    note.start = m.beat;
                    note.length = 0.25;
                    note.note = n;
                    note.velocity = m.msg.getVelocity();
                    note.channel = m.msg.getChannel();
                    open[static_cast<size_t>(n)] = static_cast<int>(notes.size());
                    notes.push_back(note);
                    first = std::min(first, m.beat);
                } else if (open[static_cast<size_t>(n)] >= 0) {
                    auto& note = notes[static_cast<size_t>(open[static_cast<size_t>(n)])];
                    note.length = std::max(1.0 / 64, m.beat - note.start);
                    open[static_cast<size_t>(n)] = -1;
                }
                last = std::max(last, m.beat);
            }
            if (!notes.empty()) {
                const double bar = project.beatsPerBar();
                const double start = std::floor(first / bar) * bar;
                for (auto& n : notes) n.start -= start;
                for (auto& t : project.tracks) {
                    if (!t.arm || t.type == TrackType::Audio) continue;
                    auto c = std::make_shared<Clip>();
                    c->kind = Clip::Kind::Midi;
                    c->name = t.name + " take";
                    c->start = start;
                    c->length = std::max(bar, std::ceil((last - start) / bar) * bar);
                    c->colour = t.colour;
                    c->notes = notes;
                    t.clips.push_back(c);
                }
            }
        }
        changed();
        return true;
    }
    // Start recording on every armed track.
    std::vector<std::unique_ptr<DawEngine::AudioTake>> takes;
    bool midi = false;
    for (auto& t : project.tracks) {
        if (!t.arm) continue;
        if (t.type != TrackType::Audio) { midi = true; continue; }
        ensureFolder();
        auto dir = project.folder.getChildFile("Audio");
        dir.createDirectory();
        auto f = dir.getNonexistentChildFile(juce::File::createLegalFileName(t.name) + " take " + juce::String(++takeCounter), ".wav", false);
        juce::WavAudioFormat wav;
        auto* stream = new juce::FileOutputStream(f);
        if (!stream->openedOk()) { delete stream; error = "Cannot write " + f.getFullPathName(); return false; }
        const int chans = t.inputStereo ? 2 : 1;
        std::unique_ptr<juce::AudioFormatWriter> w(wav.createWriterFor(stream, engine.sampleRate(), static_cast<unsigned>(chans), 24, {}, 0));
        if (!w) { error = "Cannot create a WAV writer"; return false; }
        auto take = std::make_unique<DawEngine::AudioTake>();
        take->trackId = t.id;
        take->file = f;
        take->input = t.input;
        take->channels = chans;
        take->writer = std::make_unique<juce::AudioFormatWriter::ThreadedWriter>(w.release(), writerThread, 1 << 17);
        take->peaks.assign(static_cast<size_t>(engine.sampleRate() * 3600 / DawEngine::AudioTake::kPeakBlock), 0.0f);  // up to 1 hour
        takes.push_back(std::move(take));
    }
    if (takes.empty() && !midi) { error = "Arm a track (R) to record"; return false; }
    if (project.click.countInBars > 0 && !engine.isPlaying()) {
        const double spb = engine.sampleRate() * 60.0 / project.bpm;
        engine.startCountIn(static_cast<int64_t>(project.click.countInBars * project.beatsPerBar() * spb));
    }
    engine.startRecording(std::move(takes), midi);
    sendChangeMessage();
    return true;
}

// ---------------------------------------------------------------- files

void Session::newProject() {
    if (engine.isRecording()) engine.stopRecording();
    engine.stop();
    project = Project();
    undoStack.clear();
    redoStack.clear();
    selectedTrack = -1;
    engine.locate(0);
    changed(false);
    dirty = false;
}

juce::var Session::deviceToVar(const Device& d) const {
    auto v = obj();
    set(v, "name", d.name);
    set(v, "bypass", d.bypass);
    if (d.builtinId.isNotEmpty()) set(v, "builtin", d.builtinId);
    else if (auto xml = d.desc.createXml()) set(v, "plugin", xml->toString());
    juce::MemoryBlock mb;
    if (d.processor) d.processor->getStateInformation(mb);
    else mb = d.savedState;
    if (mb.getSize() > 0) set(v, "state", mb.toBase64Encoding());
    return v;
}

std::shared_ptr<Device> Session::deviceFromVar(const juce::var& v) {
    if (!v.isObject()) return nullptr;
    juce::PluginDescription desc;
    const auto builtin = v["builtin"].toString();
    if (builtin.isEmpty()) {
        if (auto xml = juce::parseXML(v["plugin"].toString())) desc.loadFromXml(*xml);
    }
    juce::MemoryBlock state;
    state.fromBase64Encoding(v["state"].toString());
    juce::String err;
    auto d = makeDevice(builtin, desc, err);
    if (!d) {
        d = std::make_shared<Device>();
        d->name = v["name"].toString();
        d->builtinId = builtin;
        d->desc = desc;
        d->missing = err.isNotEmpty() ? err : "Not installed";
        d->savedState = state;
        return d;
    }
    if (state.getSize() > 0) d->processor->setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    d->bypass = flag(v, "bypass", false);
    return d;
}

bool Session::saveAs(const juce::File& folder, juce::String& error) {
    if (folder == juce::File()) { error = "Choose a project folder"; return false; }
    if (!folder.createDirectory()) { error = "Cannot create " + folder.getFullPathName(); return false; }
    auto root = obj();
    set(root, "format", "metalidim-studio");
    set(root, "version", 1);
    set(root, "appVersion", METALIDIM_VERSION);
    set(root, "name", folder.getFileName());
    set(root, "bpm", project.bpm);
    set(root, "num", project.num);
    set(root, "den", project.den);
    set(root, "loop", project.loop);
    set(root, "loopStart", project.loopStart);
    set(root, "loopEnd", project.loopEnd);
    set(root, "metronome", project.metronome);
    {
        const auto& m = project.click;
        auto mv = obj();
        set(mv, "gainDb", m.gainDb);
        set(mv, "sound", m.sound);
        set(mv, "accent", m.accent);
        set(mv, "subdivision", m.subdivision);
        set(mv, "onPlay", m.onPlay);
        set(mv, "onRecord", m.onRecord);
        set(mv, "countInBars", m.countInBars);
        set(mv, "countInOnPlay", m.countInOnPlay);
        set(mv, "accentFile", m.accentFile.getFullPathName());
        set(mv, "beatFile", m.beatFile.getFullPathName());
        set(root, "click", mv);
    }
    set(root, "masterDb", project.masterDb);
    juce::Array<juce::var> master;
    for (const auto& d : project.masterInserts) master.add(deviceToVar(*d));
    set(root, "masterInserts", master);
    auto audioDir = folder.getChildFile("Audio");
    juce::Array<juce::var> tracks;
    for (auto& t : project.tracks) {
        auto tv = obj();
        set(tv, "name", t.name);
        set(tv, "type", typeToString(t.type));
        set(tv, "colour", t.colour.toString());
        set(tv, "volumeDb", t.volumeDb);
        set(tv, "pan", t.pan);
        set(tv, "mute", t.mute);
        set(tv, "solo", t.solo);
        set(tv, "monitor", t.monitor);
        set(tv, "input", t.input);
        set(tv, "inputStereo", t.inputStereo);
        set(tv, "generatorOn", t.generatorOn);
        set(tv, "sendMidiOut", t.sendMidiOut);
        if (t.instrument) set(tv, "instrument", deviceToVar(*t.instrument));
        juce::Array<juce::var> ins;
        for (const auto& d : t.inserts) ins.add(deviceToVar(*d));
        set(tv, "inserts", ins);
        if (t.generator) {
            juce::MemoryBlock mb;
            t.generator->getStateInformation(mb);
            set(tv, "generator", mb.toBase64Encoding());
        }
        juce::Array<juce::var> clips;
        for (auto& cp : t.clips) {
            auto cv = obj();
            set(cv, "kind", cp->kind == Clip::Kind::Audio ? "audio" : "midi");
            set(cv, "name", cp->name);
            set(cv, "start", cp->start);
            set(cv, "length", cp->length);
            set(cv, "colour", cp->colour.toString());
            set(cv, "muted", cp->muted);
            if (cp->kind == Clip::Kind::Audio) {
                // Audio lives in the project's Audio folder (copied there if it came from elsewhere).
                auto f = cp->file;
                if (!f.isAChildOf(folder) && f.existsAsFile()) {
                    audioDir.createDirectory();
                    auto dest = audioDir.getChildFile(f.getFileName());
                    if (!dest.existsAsFile()) f.copyFileTo(dest);
                    auto copy = std::make_shared<Clip>(*cp);
                    copy->file = dest;
                    cp = copy;
                    f = dest;
                }
                set(cv, "file", f.getRelativePathFrom(folder).replaceCharacter('\\', '/'));
                set(cv, "offsetSec", cp->offsetSec);
                set(cv, "lengthSec", cp->lengthSec);
                set(cv, "gainDb", cp->gainDb);
                set(cv, "fadeInSec", cp->fadeInSec);
                set(cv, "fadeOutSec", cp->fadeOutSec);
            } else {
                juce::Array<juce::var> notes;
                for (const auto& n : cp->notes) notes.add(juce::Array<juce::var>{n.start, n.length, n.note, n.velocity, n.channel});
                set(cv, "notes", notes);
            }
            clips.add(cv);
        }
        set(tv, "clips", clips);
        tracks.add(tv);
    }
    set(root, "tracks", tracks);
    auto file = folder.getChildFile("project.mdaw");
    auto tmp = file.getSiblingFile("project.mdaw.tmp");
    if (!tmp.replaceWithText(juce::JSON::toString(root)) || !tmp.moveFileTo(file)) { error = "Cannot write " + file.getFullPathName(); return false; }
    project.folder = folder;
    project.name = folder.getFileName();
    dirty = false;
    changed(false);
    return true;
}

bool Session::open(const juce::File& given, juce::String& error) {
    const auto file = given.isDirectory() ? given.getChildFile("project.mdaw") : given;
    const auto root = juce::JSON::parse(file.loadFileAsString());
    if (!root.isObject() || root["format"].toString() != "metalidim-studio") { error = file.getFileName() + " is not a Metalidim project"; return false; }
    newProject();
    const auto folder = file.getParentDirectory();
    project.folder = folder;
    project.name = folder.getFileName();
    project.bpm = num(root, "bpm", 120);
    project.num = static_cast<int>(num(root, "num", 4));
    project.den = static_cast<int>(num(root, "den", 4));
    project.loop = flag(root, "loop", false);
    project.loopStart = num(root, "loopStart", 0);
    project.loopEnd = num(root, "loopEnd", 16);
    project.metronome = flag(root, "metronome", false);
    if (const auto& mv = root["click"]; mv.isObject()) {
        auto& m = project.click;
        m.gainDb = static_cast<float>(num(mv, "gainDb", -6));
        m.sound = juce::jlimit(0, MetronomeSettings::kNumSounds - 1, static_cast<int>(num(mv, "sound", 0)));
        m.accent = flag(mv, "accent", true);
        m.subdivision = juce::jlimit(1, 4, static_cast<int>(num(mv, "subdivision", 1)));
        m.onPlay = flag(mv, "onPlay", true);
        m.onRecord = flag(mv, "onRecord", true);
        m.countInBars = juce::jlimit(0, 8, static_cast<int>(num(mv, "countInBars", 0)));
        m.countInOnPlay = flag(mv, "countInOnPlay", false);
        juce::String e;
        if (mv["accentFile"].toString().isNotEmpty()) { m.accentFile = juce::File(mv["accentFile"].toString()); m.accentSample = loadAudio(m.accentFile, e); }
        if (mv["beatFile"].toString().isNotEmpty()) { m.beatFile = juce::File(mv["beatFile"].toString()); m.beatSample = loadAudio(m.beatFile, e); }
    }
    project.masterDb = static_cast<float>(num(root, "masterDb", 0));
    juce::StringArray missing;
    auto noteMissing = [&](const std::shared_ptr<Device>& d) { if (d && d->missing.isNotEmpty()) missing.add(d->name + ": " + d->missing); };
    if (auto* arr = root["masterInserts"].getArray())
        for (const auto& v : *arr) if (auto d = deviceFromVar(v)) { noteMissing(d); project.masterInserts.push_back(d); }
    if (auto* arr = root["tracks"].getArray()) {
        for (const auto& tv : *arr) {
            Track t;
            t.id = newId();
            t.name = tv["name"].toString();
            t.type = typeFromString(tv["type"].toString());
            t.colour = juce::Colour::fromString(tv["colour"].toString());
            t.volumeDb = static_cast<float>(num(tv, "volumeDb", 0));
            t.pan = static_cast<float>(num(tv, "pan", 0));
            t.mute = flag(tv, "mute", false);
            t.solo = flag(tv, "solo", false);
            t.monitor = flag(tv, "monitor", false);
            t.input = static_cast<int>(num(tv, "input", 0));
            t.inputStereo = flag(tv, "inputStereo", false);
            t.generatorOn = flag(tv, "generatorOn", true);
            t.sendMidiOut = flag(tv, "sendMidiOut", false);
            if (tv["instrument"].isObject()) { t.instrument = deviceFromVar(tv["instrument"]); noteMissing(t.instrument); }
            if (auto* ins = tv["inserts"].getArray())
                for (const auto& v : *ins) if (auto d = deviceFromVar(v)) { noteMissing(d); t.inserts.push_back(d); }
            if (t.type == TrackType::Drums) {
                t.generator = makeGenerator();
                juce::MemoryBlock mb;
                mb.fromBase64Encoding(tv["generator"].toString());
                if (mb.getSize() > 0) t.generator->setStateInformation(mb.getData(), static_cast<int>(mb.getSize()));
                t.generator->followHost = true;
                if (t.instrument && t.instrument->processor) t.generator->previewKit = false;
            }
            if (auto* clips = tv["clips"].getArray()) {
                for (const auto& cv : *clips) {
                    auto c = std::make_shared<Clip>();
                    c->kind = cv["kind"].toString() == "audio" ? Clip::Kind::Audio : Clip::Kind::Midi;
                    c->name = cv["name"].toString();
                    c->start = num(cv, "start", 0);
                    c->length = num(cv, "length", 4);
                    c->colour = juce::Colour::fromString(cv["colour"].toString());
                    c->muted = flag(cv, "muted", false);
                    if (c->kind == Clip::Kind::Audio) {
                        c->file = folder.getChildFile(cv["file"].toString());
                        c->offsetSec = num(cv, "offsetSec", 0);
                        c->lengthSec = num(cv, "lengthSec", 0);
                        c->gainDb = static_cast<float>(num(cv, "gainDb", 0));
                        c->fadeInSec = num(cv, "fadeInSec", 0);
                        c->fadeOutSec = num(cv, "fadeOutSec", 0);
                        juce::String err;
                        c->audio = loadAudio(c->file, err);
                        if (!c->audio) missing.add(err);
                    } else if (auto* notes = cv["notes"].getArray()) {
                        for (const auto& nv : *notes) {
                            MidiNote n;
                            n.start = static_cast<double>(nv[0]);
                            n.length = static_cast<double>(nv[1]);
                            n.note = juce::jlimit(0, 127, static_cast<int>(nv[2]));
                            n.velocity = juce::jlimit(1, 127, static_cast<int>(nv[3]));
                            n.channel = nv.size() > 4 ? juce::jlimit(1, 16, static_cast<int>(nv[4])) : 1;
                            c->notes.push_back(n);
                        }
                    }
                    t.clips.push_back(c);
                }
            }
            project.tracks.push_back(std::move(t));
        }
    }
    selectedTrack = project.tracks.empty() ? -1 : 0;
    changed(false);
    dirty = false;
    if (!missing.isEmpty()) {
        error = "Opened with problems:\n" + missing.joinIntoString("\n");
        if (onMessage) onMessage("Some plugins or audio files are missing");
    }
    return true;
}

double Session::endBeat() const {
    double end = 0;
    for (const auto& t : project.tracks) {
        for (const auto& c : t.clips) end = std::max(end, c->end());
        if (t.generator && t.generatorOn && !t.mute)
            end = std::max(end, static_cast<double>(t.generator->state.song.totalLength()) / mdm::kPPQ);
    }
    return end;
}

bool Session::exportMixdown(const juce::File& wav, juce::String& error, const std::function<bool(double)>& progress) {
    const double end = endBeat();
    if (end <= 0) { error = "Nothing to export"; return false; }
    if (engine.isRecording()) { error = "Stop recording first"; return false; }
    const double rate = engine.sampleRate() > 0 ? engine.sampleRate() : 48000.0;
    const int blk = 512;
    if (devices) devices->removeAudioCallback(&engine);
    engine.prepareOffline(rate, blk);
    engine.setNonRealtime(true);
    engine.stop();
    engine.locate(0);
    engine.play();
    wav.deleteFile();
    bool ok = true;
    {
        juce::WavAudioFormat fmt;
        std::unique_ptr<juce::AudioFormatWriter> w(fmt.createWriterFor(new juce::FileOutputStream(wav), rate, 2, 24, {}, 0));
        if (!w) { error = "Cannot write " + wav.getFullPathName(); ok = false; }
        else {
            const auto total = static_cast<int64_t>((end * 60.0 / project.bpm + 2.0) * rate);  // + 2 s for tails
            juce::AudioBuffer<float> buf(2, blk);
            for (int64_t done = 0; done < total; done += blk) {
                const int n = static_cast<int>(std::min<int64_t>(blk, total - done));
                buf.clear();
                engine.renderOffline(buf, n);
                w->writeFromAudioSampleBuffer(buf, 0, n);
                if (progress && !progress(static_cast<double>(done) / static_cast<double>(total))) { error = "Cancelled"; ok = false; break; }
            }
        }
    }
    engine.stop();
    engine.stop();  // second stop returns to the start
    engine.setNonRealtime(false);
    if (devices) devices->addAudioCallback(&engine);
    if (!ok) wav.deleteFile();
    return ok;
}

bool Session::setMidiOutput(const juce::String& id) {
    engine.midiOut = nullptr;
    juce::Thread::sleep(20);  // let a running audio block finish with the old output
    if (midiOutput) midiOutput->stopBackgroundThread();
    midiOutput.reset();
    if (id.isEmpty()) return true;
    midiOutput = juce::MidiOutput::openDevice(id);
    if (!midiOutput) return false;
    midiOutput->startBackgroundThread();
    engine.midiOut = midiOutput.get();
    return true;
}

}  // namespace daw
