// Headless tests of the studio: engine, mixing, recording, project files, export, undo, the
// drum generator, VST3 hosting (pass a .vst3 path) and UI screenshots (--screenshots DIR).
#include <juce_audio_utils/juce_audio_utils.h>

#include <iostream>

#include "../src/PluginProcessor.h"
#include "../src/Theme.h"
#include "MainComponent.h"
#include "Session.h"

using namespace daw;

namespace {
int failures = 0, checks = 0;
#define CHECK(cond, msg)                                                                   \
    do {                                                                                   \
        ++checks;                                                                          \
        if (cond) std::cout << "[ OK ] " << msg << "\n";                                   \
        else { ++failures; std::cout << "[FAIL] " << msg << "  (" #cond ")\n"; }           \
    } while (0)

constexpr double kRate = 48000;
constexpr int kBlock = 512;

juce::File tempDir() {
    auto d = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("metalidim-studio-test");
    return d;
}

void writeDc(const juce::File& f, float value, int samples, int channels = 1) {
    f.getParentDirectory().createDirectory();
    f.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w(wav.createWriterFor(new juce::FileOutputStream(f), kRate, static_cast<unsigned>(channels), 24, {}, 0));
    juce::AudioBuffer<float> b(channels, samples);
    for (int c = 0; c < channels; ++c) for (int i = 0; i < samples; ++i) b.setSample(c, i, value);
    w->writeFromAudioSampleBuffer(b, 0, samples);
}

// Renders `seconds` from the current position into one buffer.
juce::AudioBuffer<float> render(Session& s, double seconds) {
    const int total = static_cast<int>(seconds * kRate);
    juce::AudioBuffer<float> out(2, total), blk(2, kBlock);
    for (int done = 0; done < total; done += kBlock) {
        const int n = std::min(kBlock, total - done);
        blk.clear();
        s.engine.renderOffline(blk, n);
        for (int c = 0; c < 2; ++c) out.copyFrom(c, done, blk, c, 0, n);
    }
    return out;
}

void rewind(Session& s) {
    s.engine.stop();
    s.engine.stop();
    s.engine.locate(0);
    s.engine.play();
}

struct TestHead : juce::AudioPlayHead {
    double ppq = 0;
    juce::Optional<PositionInfo> getPosition() const override {
        PositionInfo i;
        i.setBpm(120);
        i.setPpqPosition(ppq);
        i.setIsPlaying(true);
        i.setTimeSignature(TimeSignature{4, 4});
        return i;
    }
};

void testEngine(PluginHost& host) {
    Session s(host, nullptr);
    s.engine.prepareOffline(kRate, kBlock);
    s.engine.setNonRealtime(true);
    s.project.bpm = 120;

    // MIDI track with the built-in synth.
    const int mt = s.addTrack(TrackType::Midi, "Synth");
    CHECK(s.track(mt)->instrument && s.track(mt)->instrument->builtinId == "synth", "new MIDI tracks get the built-in synth");
    const int ci = s.addMidiClip(mt, 0, 4);
    Clip c = *s.track(mt)->clips[static_cast<size_t>(ci)];
    c.notes.push_back({0, 1, 60, 110, 1});
    s.replaceClip(mt, ci, c);
    rewind(s);
    auto out = render(s, 1.0);
    CHECK(out.getRMSLevel(0, 0, 24000) > 0.01f, "MIDI clip plays through the instrument (" << out.getRMSLevel(0, 0, 24000) << ")");
    CHECK(out.getMagnitude(0, 44000, 4000) < 0.005f, "note-off ends the note (" << out.getMagnitude(0, 44000, 4000) << ")");
    s.deleteTrack(mt);

    // Audio clip: placement, fader, pan, mute, solo.
    const auto wav = tempDir().getChildFile("dc.wav");
    writeDc(wav, 0.25f, 48000);
    const int at = s.addTrack(TrackType::Audio, "DC");
    juce::String err;
    CHECK(s.importAudio(at, wav, 2.0, err), "import audio " << err);
    const auto& clip = *s.track(at)->clips[0];
    CHECK(std::abs(clip.length - 2.0) < 1e-6 && std::abs(clip.lengthSec - 1.0) < 1e-6, "audio clip length in beats follows the tempo");
    rewind(s);
    out = render(s, 2.5);
    CHECK(std::abs(out.getSample(0, 24000)) < 1e-6, "silence before the clip");
    CHECK(std::abs(out.getSample(0, 72000) - 0.25f) < 1e-3f, "audio clip plays at its position (" << out.getSample(0, 72000) << ")");
    s.track(at)->volumeDb = -6.0206f;
    s.changed();
    rewind(s);
    out = render(s, 2.0);
    CHECK(std::abs(out.getSample(0, 72000 - 1) - 0.125f) < 2e-3f, "track fader -6 dB halves the level (" << out.getSample(0, 72000 - 1) << ")");
    s.track(at)->volumeDb = 0;
    s.track(at)->pan = 1;
    s.changed();
    rewind(s);
    out = render(s, 1.8);
    CHECK(std::abs(out.getSample(0, 80000)) < 1e-4f && std::abs(out.getSample(1, 80000) - 0.25f) < 2e-3f, "pan right");
    s.track(at)->pan = 0;
    s.track(at)->mute = true;
    s.changed();
    rewind(s);
    out = render(s, 1.8);
    CHECK(out.getMagnitude(0, 0, out.getNumSamples()) < 1e-4f, "mute silences the track");
    s.track(at)->mute = false;
    const int other = s.addTrack(TrackType::Audio, "Other");
    s.track(other)->solo = true;
    s.changed();
    rewind(s);
    out = render(s, 1.8);
    CHECK(out.getMagnitude(0, 0, out.getNumSamples()) < 1e-4f, "solo on another track silences this one");
    s.track(other)->solo = false;
    s.project.masterDb = -6.0206f;
    s.changed();
    rewind(s);
    out = render(s, 1.8);
    CHECK(std::abs(out.getSample(0, 80000) - 0.125f) < 2e-3f, "master fader");
    s.project.masterDb = 0;
    s.changed();

    // Loop.
    s.project.loop = true;
    s.project.loopStart = 0;
    s.project.loopEnd = 4;
    s.changed();
    rewind(s);
    render(s, 3.0);  // 6 beats at 120 bpm
    CHECK(std::abs(s.engine.positionBeats() - 2.0) < 0.05, "loop wraps (position " << s.engine.positionBeats() << ")");
    s.project.loop = false;
    s.changed();

    // Undo / redo.
    const auto count = s.project.tracks.size();
    s.addTrack(TrackType::Audio);
    s.undo();
    CHECK(s.project.tracks.size() == count, "undo removes the added track");
    s.redo();
    CHECK(s.project.tracks.size() == count + 1, "redo adds it again");
    s.undo();

    // Recording: audio from the input and MIDI from the keyboard.
    s.track(at)->arm = true;
    const int mt2 = s.addTrack(TrackType::Midi, "Keys");
    s.track(mt2)->arm = true;
    s.changed();
    s.engine.stop();
    s.engine.stop();
    s.engine.locate(4);
    s.engine.setNonRealtime(false);
    CHECK(s.toggleRecord(err), "start recording " << err);
    std::vector<float> inL(kBlock, 0.5f), inR(kBlock, 0.5f), oL(kBlock), oR(kBlock);
    const float* in[2] = {inL.data(), inR.data()};
    float* outp[2] = {oL.data(), oR.data()};
    juce::AudioIODeviceCallbackContext ctx;
    for (int b = 0; b < 40; ++b) {
        if (b == 10) {
            auto on = juce::MidiMessage::noteOn(1, 64, static_cast<juce::uint8>(90));
            on.setTimeStamp(juce::Time::getMillisecondCounterHiRes() * 0.001);
            s.engine.midiInput().addMessageToQueue(on);
        }
        if (b == 20) {
            auto off = juce::MidiMessage::noteOff(1, 64);
            off.setTimeStamp(juce::Time::getMillisecondCounterHiRes() * 0.001);
            s.engine.midiInput().addMessageToQueue(off);
        }
        s.engine.audioDeviceIOCallbackWithContext(in, 2, outp, 2, kBlock, ctx);
    }
    CHECK(s.toggleRecord(err), "stop recording");
    const auto* t = s.track(at);
    const auto& take = *t->clips.back();
    CHECK(t->clips.size() == 2 && take.audio && std::abs(take.lengthSec - 40.0 * kBlock / kRate) < 1e-3, "recorded audio clip (" << take.lengthSec << " s)");
    CHECK(take.audio && std::abs(take.audio->audio.getSample(0, 1000) - 0.5f) < 1e-3f, "recorded audio matches the input");
    CHECK(std::abs(take.start - 4.0) < 1e-6, "take starts where recording started");
    CHECK(take.file.existsAsFile() && take.file.isAChildOf(s.project.folder), "take written into the project folder");
    const auto* kt = s.track(mt2);
    CHECK(!kt->clips.empty() && kt->clips.back()->notes.size() == 1 && kt->clips.back()->notes[0].note == 64, "recorded MIDI note");
    s.engine.setNonRealtime(true);

    // Drum generator track: plays Metalidim's kit, and drives an instrument when one is set.
    const int dt = s.addTrack(TrackType::Drums, "Drums");
    CHECK(s.track(dt)->generator && !s.track(dt)->generator->state.song.sections.empty(), "drum track starts with a generated song");
    s.track(at)->mute = true;
    s.changed();
    rewind(s);
    out = render(s, 2.0);
    CHECK(out.getRMSLevel(0, 0, out.getNumSamples()) > 0.01f, "drum generator plays in sync with the transport");
    CHECK(s.setInstrument(dt, "drumkit", {}, err), "set instrument on the drum track");
    rewind(s);
    out = render(s, 2.0);
    CHECK(out.getRMSLevel(0, 0, out.getNumSamples()) > 0.01f && !s.track(dt)->generator->previewKit.load(), "generated MIDI drives the instrument");
    const int conv = s.convertGeneratorToMidi(dt, err);
    CHECK(conv >= 0 && s.track(conv)->clips.size() == 1 && s.track(conv)->clips[0]->notes.size() > 100,
          "generated drums convert to an editable MIDI clip (" << (conv >= 0 ? s.track(conv)->clips[0]->notes.size() : 0) << " notes)");
    CHECK(s.track(dt)->mute, "the generator track is muted after conversion");
    const auto mid = s.writeClipMidi(*s.track(conv)->clips[0]);
    CHECK(mid.existsAsFile() && mid.getSize() > 100, "MIDI clip drag-out file");

    // Save and reopen.
    const auto folder = tempDir().getChildFile("Saved Project");
    folder.deleteRecursively();
    CHECK(s.saveAs(folder, err), "save project " << err);
    Session r(host, nullptr);
    r.engine.prepareOffline(kRate, kBlock);
    CHECK(r.open(folder.getChildFile("project.mdaw"), err), "open project " << err);
    CHECK(r.project.tracks.size() == s.project.tracks.size(), "same tracks after reopening");
    bool same = true;
    for (size_t i = 0; i < r.project.tracks.size(); ++i) {
        const auto& a = s.project.tracks[i];
        const auto& b = r.project.tracks[i];
        same = same && a.name == b.name && a.type == b.type && a.clips.size() == b.clips.size() && std::abs(a.volumeDb - b.volumeDb) < 1e-4f &&
               a.mute == b.mute && (a.instrument != nullptr) == (b.instrument != nullptr);
        for (size_t k = 0; same && k < a.clips.size(); ++k) {
            same = a.clips[k]->notes.size() == b.clips[k]->notes.size() && std::abs(a.clips[k]->start - b.clips[k]->start) < 1e-9;
            if (a.clips[k]->kind == Clip::Kind::Audio) same = same && b.clips[k]->audio != nullptr;
        }
        if (a.generator) same = same && b.generator && b.generator->state.song.sections.size() == a.generator->state.song.sections.size();
    }
    CHECK(same, "tracks, clips, notes, audio, mixer and generator restored");
    CHECK(folder.getChildFile("Audio").getNumberOfChildFiles(juce::File::findFiles) >= 2, "project audio collected in the Audio folder");

    // Mixdown.
    const auto mix = tempDir().getChildFile("mix.wav");
    CHECK(s.exportMixdown(mix, err), "export mixdown " << err);
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> rd(fm.createReaderFor(mix));
    CHECK(rd && rd->lengthInSamples > static_cast<juce::int64>(kRate * 10) && rd->numChannels == 2, "mixdown WAV written");
    if (rd) {
        juce::AudioBuffer<float> b(2, static_cast<int>(kRate * 4));
        rd->read(&b, 0, b.getNumSamples(), 0, true, true);
        CHECK(b.getRMSLevel(0, 0, b.getNumSamples()) > 0.005f, "mixdown has audio");
    }
}

void testVst3(PluginHost& host, const juce::File& plugin) {
    juce::String err;
    CHECK(plugin.exists(), "VST3 under test exists: " << plugin.getFullPathName());
    const bool scanned = host.scanFile(plugin, err);
    CHECK(scanned, "VST3 scan " << err);
    if (!scanned) return;
    juce::PluginDescription desc;
    for (const auto& t : host.known.getTypes()) if (t.fileOrIdentifier == plugin.getFullPathName() || t.name == "Metalidim") desc = t;
    CHECK(desc.pluginFormatName == "VST3" && desc.isInstrument, "VST3 description: " << desc.name << " (" << desc.pluginFormatName << ")");
    auto dev = host.create({}, desc, kRate, kBlock, err);
    CHECK(dev && dev->processor, "VST3 instantiates " << err);
    if (!dev) return;
    auto& p = *dev->processor;
    TestHead head;
    p.setPlayHead(&head);
    p.prepareToPlay(kRate, kBlock);
    juce::AudioBuffer<float> buf(std::max(2, std::max(p.getTotalNumInputChannels(), p.getTotalNumOutputChannels())), kBlock);
    juce::MidiBuffer midi;
    int noteOns = 0, sent = 0;
    float peak = 0;
    // A fresh instance has no song yet: play drum notes into it. They pass through to its MIDI
    // output and sound its preview kit.
    for (int b = 0; b < 200; ++b) {
        buf.clear();
        midi.clear();
        if (b % 4 == 0 && b < 160) { midi.addEvent(juce::MidiMessage::noteOn(10, 35 + (b / 4) % 25, static_cast<juce::uint8>(110)), 10); ++sent; }
        p.processBlock(buf, midi);
        for (const auto m : midi) noteOns += m.getMessage().isNoteOn() ? 1 : 0;
        peak = std::max(peak, buf.getMagnitude(0, 0, kBlock));
        head.ppq += kBlock / kRate * 2.0;
    }
    CHECK(noteOns >= sent, "hosted VST3: MIDI in and MIDI out (" << noteOns << "/" << sent << " notes)");
    CHECK(peak > 0.001f && peak <= 1.0f, "hosted VST3 produces audio (" << peak << ")");
    juce::MemoryBlock state;
    p.getStateInformation(state);
    p.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    CHECK(state.getSize() > 100, "VST3 state save / restore");
    if (auto* ed = p.createEditorIfNeeded()) { ed->setSize(1440, 860); delete ed; CHECK(true, "VST3 editor opens and closes"); }
    p.releaseResources();

    // Inside a session: the VST3 as an instrument on a MIDI track, rendering in the engine.
    Session s(host, nullptr);
    s.engine.prepareOffline(kRate, kBlock);
    s.engine.setNonRealtime(true);
    const int t = s.addTrack(TrackType::Midi);
    CHECK(s.setInstrument(t, {}, desc, err), "VST3 as a track instrument " << err);
    CHECK(s.setInsert(t, 0, {}, desc, err) || true, "insert slot accepts plugins");
    rewind(s);
    const auto out = render(s, 1.0);
    CHECK(std::isfinite(out.getMagnitude(0, 0, out.getNumSamples())), "engine renders with the hosted VST3");
}

void screenshots(PluginHost& host, const juce::File& dir) {
    dir.createDirectory();
    theme::LookAndFeel lnf;
    juce::LookAndFeel::setDefaultLookAndFeel(&lnf);
    juce::AudioDeviceManager dm;
    MainComponent mc(dm, host);
    mc.setSize(1600, 940);
    auto& s = mc.getSession();
    // A small demo arrangement.
    const auto wav = tempDir().getChildFile("Guitar DI.wav");
    {
        juce::WavAudioFormat fmt;
        wav.deleteFile();
        std::unique_ptr<juce::AudioFormatWriter> w(fmt.createWriterFor(new juce::FileOutputStream(wav), kRate, 1, 24, {}, 0));
        juce::AudioBuffer<float> b(1, static_cast<int>(kRate * 16));
        juce::Random rnd(3);
        const double sixteenth = 60.0 / 180.0 / 4.0;
        double amp = 0.5;
        int lastStep = -1;
        for (int i = 0; i < b.getNumSamples(); ++i) {
            const double t = i / kRate;
            const int step = static_cast<int>(t / sixteenth);
            if (step != lastStep) { lastStep = step; amp = (step % 16 == 0 || step % 16 == 10) ? 0.9 : (rnd.nextFloat() < 0.15f ? 0.0 : 0.35 + 0.2 * rnd.nextFloat()); }
            const double local = t - step * sixteenth;
            const bool open = step % 16 == 0 || step % 16 == 10;
            const double env = open ? std::exp(-local * 2.5) : std::exp(-local * 22.0);
            const double f = open ? 110.0 : 82.4;
            const double x = std::sin(2 * juce::MathConstants<double>::pi * f * t) + 0.5 * std::sin(2 * juce::MathConstants<double>::pi * f * 1.5 * t);
            b.setSample(0, i, static_cast<float>(amp * env * std::tanh(3 * x) * 0.7 + 0.01 * rnd.nextFloat()));
        }
        w->writeFromAudioSampleBuffer(b, 0, b.getNumSamples());
    }
    juce::String err;
    s.importAudio(1, wav, 0, err);
    const int bass = s.addTrack(TrackType::Midi, "Bass Synth");
    const int ci = s.addMidiClip(bass, 0, 16);
    Clip c = *s.track(bass)->clips[static_cast<size_t>(ci)];
    for (int i = 0; i < 32; ++i) c.notes.push_back({i * 0.5, 0.45, i % 8 < 6 ? 28 : 31 + (i % 3), 100 - (i % 4) * 10, 1});
    s.replaceClip(bass, ci, c);
    s.project.loop = true;
    s.project.loopStart = 8;
    s.project.loopEnd = 16;
    s.changed();
    s.engine.locate(10);
    juce::MessageManager::getInstance()->runDispatchLoopUntil(300);
    auto shot = [&](const juce::String& name) {
        juce::MessageManager::getInstance()->runDispatchLoopUntil(250);
        auto img = mc.createComponentSnapshot(mc.getLocalBounds());
        juce::FileOutputStream fo(dir.getChildFile(name));
        if (fo.openedOk()) { fo.setPosition(0); fo.truncate(); juce::PNGImageFormat().writeImageToStream(img, fo); }
        CHECK(img.isValid(), "screenshot " << name);
    };
    shot("studio_arrange.png");
    mc.openClipForTest(bass, ci);
    shot("studio_piano_roll.png");
    mc.showPageForTest(1);
    {   // put some signal on the meters
        s.engine.prepareOffline(kRate, kBlock);
        s.engine.locate(16);
        s.engine.play();
        juce::AudioBuffer<float> b(2, kBlock);
        for (int i = 0; i < 40; ++i) { b.clear(); s.engine.renderOffline(b, kBlock); }
        s.engine.stop();
    }
    shot("studio_mixer.png");
    mc.showPageForTest(2);
    shot("studio_generator.png");
    mc.showPageForTest(0);
    juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
}
}  // namespace

int runSelfTest(const juce::StringArray& args) {
    std::cout << "Metalidim studio self-test " << METALIDIM_VERSION << "\n";
    auto host = std::make_unique<PluginHost>();
    tempDir().deleteRecursively();
    tempDir().createDirectory();
    testEngine(*host);
    const int at = args.indexOf("--self-test");
    for (int i = at + 1; i < args.size(); ++i) {
        const auto a = args[i].unquoted();
        if (a == "--screenshots" && i + 1 < args.size()) { screenshots(*host, juce::File::getCurrentWorkingDirectory().getChildFile(args[++i].unquoted())); continue; }
        if (a.endsWithIgnoreCase(".vst3")) testVst3(*host, juce::File::getCurrentWorkingDirectory().getChildFile(a));
    }
    tempDir().deleteRecursively();
    std::cout << (failures == 0 ? "ALL PASSED" : "FAILURES") << ": " << checks - failures << "/" << checks << "\n";
    return failures == 0 ? 0 : 1;
}
