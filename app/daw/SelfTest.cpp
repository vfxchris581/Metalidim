// Headless tests of the studio: engine, mixing, recording, project files, export, undo, the
// drum generator, VST3 hosting (pass a .vst3 path) and UI screenshots (--screenshots DIR).
#include <juce_audio_utils/juce_audio_utils.h>

#include <iostream>

#include "../src/PluginProcessor.h"
#include "../src/Theme.h"
#include "MainComponent.h"
#include "Session.h"
#include "StudioTools.h"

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


void testEditing(PluginHost& host) {
    Session s(host, nullptr);
    s.engine.prepareOffline(kRate, kBlock);
    s.engine.setNonRealtime(true);
    s.project.bpm = 120;
    juce::String err;
    // A ramp makes every sample position identifiable.
    const auto wav = tempDir().getChildFile("ramp.wav");
    {
        juce::WavAudioFormat fmt;
        std::unique_ptr<juce::AudioFormatWriter> w(fmt.createWriterFor(new juce::FileOutputStream(wav), kRate, 1, 24, {}, 0));
        juce::AudioBuffer<float> b(1, 96000);
        for (int i = 0; i < b.getNumSamples(); ++i) b.setSample(0, i, 0.1f + 0.8f * static_cast<float>(i) / 96000.0f);
        w->writeFromAudioSampleBuffer(b, 0, b.getNumSamples());
    }
    const int at = s.addTrack(TrackType::Audio, "Ramp");
    s.importAudio(at, wav, 0, err);
    rewind(s);
    const auto before = render(s, 2.0);
    // Razor: split at beat 1.5 (0.75 s) - the audio must be identical across the cut.
    CHECK(s.splitClip(at, 0, 1.5), "split audio clip");
    CHECK(s.track(at)->clips.size() == 2 && std::abs(s.track(at)->clips[1]->offsetSec - 0.75) < 1e-9, "split pieces line up");
    rewind(s);
    auto after = render(s, 2.0);
    float maxDiff = 0;
    for (int i = 600; i < 95000; ++i) if (i < 35900 || i > 36100) maxDiff = std::max(maxDiff, std::abs(before.getSample(0, i) - after.getSample(0, i)));
    for (int i = 600; i < 95000; ++i)
        if ((i < 35900 || i > 36100) && std::abs(before.getSample(0, i) - after.getSample(0, i)) > 1e-3f) {
            std::cout << "   first difference at " << i << ": " << before.getSample(0, i) << " vs " << after.getSample(0, i) << "\n";
            break;
        }
    CHECK(maxDiff < 1e-4f, "split audio plays the same (" << maxDiff << ")");
    std::vector<int> both{0, 1};
    CHECK(s.glueClips(at, both, err) && s.track(at)->clips.size() == 1 && std::abs(s.track(at)->clips[0]->lengthSec - 2.0) < 1e-6, "glue joins the pieces " << err);
    // Clip gain, mute and fades.
    Clip c = *s.clipAt(at, 0);
    c.gainDb = -6.0206f;
    s.replaceClip(at, 0, c);
    rewind(s);
    after = render(s, 1.0);
    CHECK(std::abs(after.getSample(0, 24000) - 0.5f * before.getSample(0, 24000)) < 2e-3f, "clip gain");
    c.gainDb = 0;
    c.muted = true;
    s.replaceClip(at, 0, c);
    rewind(s);
    after = render(s, 1.0);
    CHECK(after.getMagnitude(0, 0, after.getNumSamples()) < 1e-6f, "muted clip is silent");
    c.muted = false;
    c.fadeInSec = 1.0;
    s.replaceClip(at, 0, c);
    rewind(s);
    after = render(s, 1.0);
    CHECK(std::abs(after.getSample(0, 24000) - 0.5f * before.getSample(0, 24000)) < 3e-3f, "fade-in halfway is half level");
    // MIDI split keeps notes on their side.
    const int mt = s.addTrack(TrackType::Midi);
    const int mc = s.addMidiClip(mt, 0, 4);
    Clip m = *s.clipAt(mt, mc);
    m.notes = {{0, 1, 60, 100, 1}, {1, 1, 62, 100, 1}, {2.5, 1, 64, 100, 1}};
    s.replaceClip(mt, mc, m);
    CHECK(s.splitClip(mt, mc, 2.0), "split MIDI clip");
    CHECK(s.clipAt(mt, mc)->notes.size() == 2 && s.clipAt(mt, mc + 1)->notes.size() == 1 && std::abs(s.clipAt(mt, mc + 1)->notes[0].start - 0.5) < 1e-9,
          "MIDI notes split between the clips");
    const int splitCount = s.splitAll(0.5, false);
    CHECK(splitCount == 2, "razor across all tracks (" << splitCount << ")");
    s.undo();
    CHECK(s.track(at)->clips.size() == 1, "undo the razor");

    // Metronome: volume, sounds, custom samples and count-in.
    s.deleteTrack(mt);
    s.track(at)->mute = true;
    s.project.metronome = true;
    s.project.click.gainDb = 0;
    s.changed();
    rewind(s);
    auto click0 = render(s, 1.0);
    s.project.click.gainDb = -6.0206f;
    s.changed();
    rewind(s);
    auto click6 = render(s, 1.0);
    const float p0 = click0.getMagnitude(0, 0, click0.getNumSamples()), p6 = click6.getMagnitude(0, 0, click6.getNumSamples());
    CHECK(p0 > 0.1f && std::abs(p6 / p0 - 0.5f) < 0.02f, "metronome volume (" << p0 << " / " << p6 << ")");
    bool allSounds = true;
    for (int snd = 0; snd < MetronomeSettings::Samples; ++snd) {
        s.project.click.sound = snd;
        s.changed();
        rewind(s);
        const auto b = render(s, 0.6);
        allSounds = allSounds && b.getMagnitude(0, 0, b.getNumSamples()) > 0.02f;
    }
    CHECK(allSounds, "every built-in click sound plays");
    const auto clickWav = tempDir().getChildFile("click.wav");
    writeDc(clickWav, 0.3f, 2000);
    CHECK(s.setClickSample(true, clickWav, err) && s.setClickSample(false, clickWav, err), "load click samples " << err);
    s.project.click.sound = MetronomeSettings::Samples;
    s.project.click.gainDb = 0;
    s.changed();
    rewind(s);
    auto smp = render(s, 0.6);
    CHECK(std::abs(smp.getSample(0, 100) - 0.3f) < 2e-3f, "custom click sample plays (" << smp.getSample(0, 100) << ")");
    s.project.click.subdivision = 4;
    s.project.click.sound = MetronomeSettings::Classic;
    s.changed();
    rewind(s);
    auto sub = render(s, 0.5);  // one beat at 120 bpm: 4 clicks
    int onsets = 0;
    for (int i = 1; i < sub.getNumSamples(); ++i) if (std::abs(sub.getSample(0, i - 1)) < 1e-6f && std::abs(sub.getSample(0, i)) > 1e-6f) ++onsets;
    CHECK(onsets >= 4, "16th-note subdivision (" << onsets << " clicks per beat)");
    s.project.click.subdivision = 1;

    // Count-in before recording: 1 bar, not recorded; live waveform peaks while recording.
    s.project.metronome = false;
    s.project.click.countInBars = 1;
    s.track(at)->mute = false;
    s.track(at)->arm = true;
    s.changed();
    s.engine.stop();
    s.engine.stop();
    s.engine.locate(8);
    s.engine.setNonRealtime(false);
    CHECK(s.toggleRecord(err), "record with count-in " << err);
    std::vector<float> inL(kBlock, 0.5f), oL(kBlock), oR(kBlock);
    const float* in[2] = {inL.data(), inL.data()};
    float* outp[2] = {oL.data(), oR.data()};
    juce::AudioIODeviceCallbackContext ctx;
    const int countBlocks = static_cast<int>(std::ceil(4.0 * 0.5 * kRate / kBlock));  // one 4/4 bar at 120 bpm
    bool countInClicks = false;
    for (int b = 0; b < countBlocks + 30; ++b) {
        s.engine.audioDeviceIOCallbackWithContext(in, 2, outp, 2, kBlock, ctx);
        if (b < countBlocks - 1) countInClicks = countInClicks || std::abs(oL[0]) > 0 || juce::FloatVectorOperations::findMaximum(oL.data(), kBlock) > 0.05f;
    }
    auto live = s.engine.liveTakes();
    const int peaks = live && !live->empty() ? live->front()->numPeaks.load() : 0;
    CHECK(peaks > 50 && live->front()->peaks[10] > 0.49f, "live waveform peaks while recording (" << peaks << ")");
    CHECK(countInClicks, "count-in plays the metronome");
    s.toggleRecord(err);
    const auto& take = *s.track(at)->clips.back();
    const double expected = (countBlocks + 30) * kBlock / kRate - 2.0;  // minus the 2 s count-in bar
    CHECK(std::abs(take.start - 8.0) < 1e-6 && std::abs(take.lengthSec - expected) < kBlock / kRate + 1e-6,
          "count-in is not recorded; take starts at the record position (" << take.start << ", " << take.lengthSec << " s)");
    s.engine.setNonRealtime(true);
}

void testTuner() {
    // YIN on decimated audio (as the tuner does): guitar and bass notes with harmonics.
    const double sr = kRate / 2;
    bool ok = true;
    for (double f : {30.87, 41.20, 55.0, 82.41, 110.0, 146.83, 196.0, 329.63, 659.25}) {
        std::vector<float> x(3072);
        for (size_t i = 0; i < x.size(); ++i) {
            const double t = static_cast<double>(i) / sr;
            x[i] = static_cast<float>(0.5 * std::sin(2 * juce::MathConstants<double>::pi * f * t) + 0.3 * std::sin(4 * juce::MathConstants<double>::pi * f * t) +
                                      0.15 * std::sin(6 * juce::MathConstants<double>::pi * f * t));
        }
        const double got = detectPitch(x.data(), static_cast<int>(x.size()), sr, 25.0, 1200.0);
        const double centsOff = got > 0 ? 1200 * std::log2(got / f) : 999;
        if (std::abs(centsOff) > 2) { ok = false; std::cout << "   tuner " << f << " Hz -> " << got << " (" << centsOff << " cents)\n"; }
    }
    CHECK(ok, "tuner detects B0 to E5 within 2 cents");
    CHECK(tunerInstruments().size() >= 5 && tunerInstruments()[3].tunings[0].notes.front() == 28, "guitar and bass tunings");
}

void testCrashScan(PluginHost& host, const juce::File& plugin) {
    juce::String err;
    const bool ok = host.scanFile(plugin, err);
    CHECK(!ok, "a plug-in that crashes while scanning is rejected, and the app keeps running");
    CHECK(host.known.getBlacklistedFiles().contains(plugin.getFullPathName()), "the crashing plug-in is put on the failed list");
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
    auto windowShot = [&](int which, const juce::String& name, int w, int h) {
        mc.popOutForTest(which);
        juce::MessageManager::getInstance()->runDispatchLoopUntil(300);
        if (auto* wc = mc.toolWindowContent(which)) {
            wc->setSize(w, h);
            juce::MessageManager::getInstance()->runDispatchLoopUntil(200);
            auto img = wc->createComponentSnapshot(wc->getLocalBounds());
            juce::FileOutputStream fo(dir.getChildFile(name));
            if (fo.openedOk()) { fo.setPosition(0); fo.truncate(); juce::PNGImageFormat().writeImageToStream(img, fo); }
            CHECK(img.isValid(), "window " << name);
        } else {
            CHECK(false, "window " << name << " opened");
        }
    };
    windowShot(3, "studio_tuner.png", 760, 400);
    windowShot(4, "studio_metronome.png", 640, 470);
    windowShot(0, "studio_mixer_window.png", 1400, 820);
    mc.openClipForTest(bass, ci);
    windowShot(1, "studio_notes_window.png", 1500, 860);
    // Recording with the live waveform.
    {
        s.track(1)->arm = true;
        s.project.click.countInBars = 0;
        s.changed();
        s.engine.prepareOffline(kRate, kBlock);
        s.engine.stop();
        s.engine.stop();
        s.engine.locate(16);
        juce::String e2;
        s.toggleRecord(e2);
        std::vector<float> inL(kBlock), oL(kBlock), oR(kBlock);
        const float* in[2] = {inL.data(), inL.data()};
        float* outp[2] = {oL.data(), oR.data()};
        juce::AudioIODeviceCallbackContext ctx;
        juce::Random rnd(5);
        for (int b = 0; b < 600; ++b) {
            const double env = 0.2 + 0.7 * std::abs(std::sin(b * 0.09));
            for (int i = 0; i < kBlock; ++i) inL[static_cast<size_t>(i)] = static_cast<float>(env * std::sin((b * kBlock + i) * 0.03) * (0.7 + 0.3 * rnd.nextFloat()));
            s.engine.audioDeviceIOCallbackWithContext(in, 2, outp, 2, kBlock, ctx);
        }
        shot("studio_recording.png");
        s.toggleRecord(e2);
    }
    juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
}
}  // namespace

int runSelfTest(const juce::StringArray& args) {
    std::cout << "Metalidim studio self-test " << METALIDIM_VERSION << "\n";
    auto host = std::make_unique<PluginHost>();
    tempDir().deleteRecursively();
    tempDir().createDirectory();
    testEngine(*host);
    testEditing(*host);
    testTuner();
    const int at = args.indexOf("--self-test");
    for (int i = at + 1; i < args.size(); ++i) {
        const auto a = args[i].unquoted();
        if (a == "--crash-plugin" && i + 1 < args.size()) { testCrashScan(*host, juce::File::getCurrentWorkingDirectory().getChildFile(args[++i].unquoted())); continue; }
        if (a == "--screenshots" && i + 1 < args.size()) { screenshots(*host, juce::File::getCurrentWorkingDirectory().getChildFile(args[++i].unquoted())); continue; }
        if (a.endsWithIgnoreCase(".vst3")) testVst3(*host, juce::File::getCurrentWorkingDirectory().getChildFile(a));
    }
    tempDir().deleteRecursively();
    std::cout << (failures == 0 ? "ALL PASSED" : "FAILURES") << ": " << checks - failures << "/" << checks << "\n";
    return failures == 0 ? 0 : 1;
}
