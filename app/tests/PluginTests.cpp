// Plugin integration tests: run the real MetalidimProcessor (the same class the VST3 and the
// standalone app use) headlessly. Checks MIDI output timing against the generated song, host
// tempo/transport sync, loop handling, state save/restore and renders a UI snapshot.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include <iostream>

#include "../src/PluginProcessor.h"
#include "metalidim/Midi.h"

using namespace mdm;

namespace {
int failures = 0;
#define EXPECT(cond, msg) do { if (!(cond)) { ++failures; std::cout << "[FAIL] " << msg << " (" #cond ")\n"; } else std::cout << "[ OK ] " << msg << "\n"; } while (0)

struct FakeHost : juce::AudioPlayHead {
    double bpm = 150, ppq = 0;
    bool playing = true;
    int num = 4, den = 4;
    juce::Optional<PositionInfo> getPosition() const override {
        PositionInfo p;
        p.setBpm(bpm);
        p.setPpqPosition(ppq);
        p.setIsPlaying(playing);
        p.setTimeSignature(TimeSignature{num, den});
        return p;
    }
};

struct Collected { std::vector<std::pair<double, int>> ons; double peak = 0; };  // (seconds, note)

Collected run(MetalidimProcessor& p, double seconds, double sr, int block, FakeHost* host) {
    Collected c;
    juce::AudioBuffer<float> buf(2, block);
    const int blocks = static_cast<int>(seconds * sr / block);
    for (int b = 0; b < blocks; ++b) {
        juce::MidiBuffer midi;
        if (host) p.setPlayHead(host);
        p.processBlock(buf, midi);
        for (const auto m : midi)
            if (m.getMessage().isNoteOn()) c.ons.push_back({(b * block + m.samplePosition) / sr, m.getMessage().getNoteNumber()});
        c.peak = std::max(c.peak, static_cast<double>(buf.getMagnitude(0, block)));
        if (host) host->ppq += block / sr * host->bpm / 60.0;
    }
    return c;
}
}  // namespace

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI gui;
    const double sr = 48000;
    const int block = 480;

    // 1. Internal transport (standalone-style playback).
    {
        MetalidimProcessor p;
        p.state.song.settings.genre = Genre::Death;
        p.state.song.settings.bpm = 180;
        p.state.song.settings.seed = 77;
        p.state.song = Generator::autoArrange(p.state.song.settings, 30);
        Generator::generateAll(p.state.song);
        p.rebuildPlayback();
        p.prepareToPlay(sr, block);
        p.followHost = false;
        p.play(0);
        auto c = run(p, 5.0, sr, block, nullptr);
        // Expected: every mapped hit whose time is < 5 s.
        auto hits = Generator::flatten(p.state.song);
        int expected = 0;
        for (const auto& h : hits) if (ticksToSeconds(h.tick, 180) < 5.0 - 0.011 && p.state.map.noteFor(h.art) >= 0) ++expected;
        EXPECT(std::abs(static_cast<int>(c.ons.size()) - expected) <= 3, "internal playback emits the song's notes (" << c.ons.size() << " vs " << expected << ")");
        // Timing: every note-on lands on a hit of the same note at the same time (sample accurate).
        double maxErr = 0;
        for (const auto& on : c.ons) {
            double best = 1e9;
            for (const auto& h : hits)
                if (p.state.map.noteFor(h.art) == on.second) best = std::min(best, std::abs(on.first - ticksToSeconds(h.tick, 180)));
            if (best > 0.002) std::cout << "   off: note " << on.second << " at " << on.first << "s, nearest hit " << best * 1000 << " ms away\n";
            maxErr = std::max(maxErr, best);
        }
        EXPECT(maxErr < 0.002, "note timing accurate to sample level (max error " << maxErr * 1000 << " ms)");
        EXPECT(c.peak > 0.01, "preview kit produces audio");
        p.stop();
        auto after = run(p, 0.2, sr, block, nullptr);
        EXPECT(after.ons.empty(), "stop silences MIDI output");
    }

    // 2. Host sync: follows DAW PPQ position and tempo (including a tempo change mid-way).
    {
        MetalidimProcessor p;
        p.state.song.settings.seed = 3;
        p.state.song = Generator::singlePart(p.state.song.settings, SectionType::Verse, 8, SectionParams{});
        Generator::generateAll(p.state.song);
        p.rebuildPlayback();
        p.prepareToPlay(sr, block);
        p.followHost = true;
        FakeHost host;
        host.bpm = 120;
        host.ppq = 4.0;  // start at bar 2
        // processBlock treats the processor as a plugin (wrapperType is undefined in this harness).
        auto c = run(p, 2.0, sr, block, &host);
        auto hits = Generator::flatten(p.state.song);
        int expected = 0;
        for (const auto& h : hits)
            if (h.tick >= 4 * kPPQ && h.tick < 8 * kPPQ - 10 && p.state.map.noteFor(h.art) >= 0) ++expected;
        EXPECT(std::abs(static_cast<int>(c.ons.size()) - expected) <= 3, "host-synced playback starts at the DAW position (" << c.ons.size() << " vs " << expected << ")");
        // Tempo change: at 240 BPM the same bar takes half the time.
        host.bpm = 240;
        auto d = run(p, 1.0, sr, block, &host);
        int expected2 = 0;
        for (const auto& h : hits)
            if (h.tick >= 8 * kPPQ - 10 && h.tick < 12 * kPPQ - 10 && p.state.map.noteFor(h.art) >= 0) ++expected2;
        EXPECT(std::abs(static_cast<int>(d.ons.size()) - expected2) <= 3, "follows DAW tempo changes (" << d.ons.size() << " vs " << expected2 << ")");
        host.playing = false;
        auto e = run(p, 0.3, sr, block, &host);
        EXPECT(e.ons.empty(), "DAW stop stops output");
        p.state.song.settings.bpm = 0;
        p.syncTempoFromHost = true;
    }

    // 3. Loop: looping the selected section wraps without hanging notes.
    {
        MetalidimProcessor p;
        p.state.song = Generator::autoArrange(p.state.song.settings, 20);
        Generator::generateAll(p.state.song);
        p.state.selectedSection = 1;
        p.rebuildPlayback();
        p.prepareToPlay(sr, block);
        p.followHost = false;
        p.loopSelection = true;
        p.play(p.state.song.sectionStart(1));
        const double secLen = ticksToSeconds(p.state.song.sectionLength(1), p.state.song.bpmOf(1));
        auto c = run(p, secLen * 2.5, sr, block, nullptr);
        auto first = c.ons.empty() ? -1 : c.ons.front().second;
        int repeatsOfFirst = 0;
        for (auto& on : c.ons) if (on.second == first) ++repeatsOfFirst;
        EXPECT(repeatsOfFirst >= 3, "loop repeats the section");
        EXPECT(p.internalPlaying.load(), "loop keeps playing past the section end");
    }

    // 4. State save/restore (what DAWs do when saving and reopening a project).
    {
        MetalidimProcessor a;
        a.state.song.settings.genre = Genre::TechDeath;
        a.state.song.settings.seed = 999;
        a.state.song = Generator::autoArrange(a.state.song.settings, 40);
        Generator::generateAll(a.state.song);
        a.state.setMap(DrumMap::factory("ssd5"));
        a.state.muted[static_cast<size_t>(Articulation::China)] = true;
        a.params.getParameter("intensity")->setValueNotifyingHost(0.33f);
        juce::MemoryBlock mb;
        a.getStateInformation(mb);
        MetalidimProcessor b;
        b.setStateInformation(mb.getData(), static_cast<int>(mb.getSize()));
        auto ea = exportMidi(a.state.song, a.state.map, MidiExportOptions{});
        auto eb = exportMidi(b.state.song, b.state.map, MidiExportOptions{});
        EXPECT(ea == eb, "restored state exports byte-identical MIDI");
        EXPECT(b.state.map.id == "ssd5", "drum map restored");
        EXPECT(b.state.muted[static_cast<size_t>(Articulation::China)], "mute state restored");
        EXPECT(std::abs(b.params.getRawParameterValue("intensity")->load() - 0.33f) < 1e-4f, "automation parameter restored");
        // Garbage state must not crash or wipe the song.
        const char junk[] = "not json";
        b.setStateInformation(junk, sizeof(junk));
        EXPECT(!b.state.song.sections.empty(), "corrupt state is ignored safely");
    }

    // 5. Standalone and plugin share one engine: same settings + seed → same MIDI as the CLI/engine.
    {
        GenerationSettings s;
        s.genre = Genre::Black;
        s.seed = 4242;
        Song viaEngine = Generator::autoArrange(s, 60);
        Generator::generateAll(viaEngine);
        MetalidimProcessor p;
        p.state.song.settings = s;
        p.state.generateNewSong(60);
        auto m = DrumMap::factory("superior3");
        viaEngine.title = p.state.song.title;
        EXPECT(exportMidi(viaEngine, m, MidiExportOptions{}) == exportMidi(p.state.song, m, MidiExportOptions{}),
               "plugin generation is identical to the shared engine");
    }

    // 6. UI snapshot with a generated song (also exercises every editor component).
    {
        MetalidimProcessor p;
        p.state.song.settings.genre = Genre::Death;
        p.state.song.settings.seed = 7;
        p.state.generateNewSong(180);
        p.state.selectSection(2);
        std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
        ed->setSize(1440, 860);
        juce::MessageManager::getInstance()->runDispatchLoopUntil(300);
        auto img = ed->createComponentSnapshot(ed->getLocalBounds());
        const auto out = juce::File::getCurrentWorkingDirectory().getChildFile(argc > 1 ? argv[1] : "metalidim_ui.png");
        juce::FileOutputStream fos(out);
        if (fos.openedOk()) { fos.setPosition(0); fos.truncate(); juce::PNGImageFormat().writeImageToStream(img, fos); }
        EXPECT(img.isValid() && img.getWidth() == 1440, "editor renders");
    }

    std::cout << (failures ? "FAILED: " : "ALL PASSED: ") << failures << " failure(s)\n";
    return failures ? 1 : 0;
}
