# Metalidim

**Metal drum generator and studio for macOS and Windows: write realistic metal drum parts, then record, mix and finish songs around them with your VST3 instruments and effects. The drum generator also runs as a VST3 plug-in in any DAW.**

![Metalidim studio](docs/studio-arrange.png)

Metalidim writes metal drum parts as MIDI, from a single groove up to a whole arrangement. The goal is parts that sound like a real drummer played them: correct stickings and footings, limb limits that depend on skill level, phrase-aware fills, transitions between sections and groove-dependent feel. You can play them through Superior Drummer 3, Steven Slate Drums 5, RS Drums or any General MIDI kit, drag them into your DAW, or export them as Standard MIDI Files.

The **Metalidim application** adds a DAW: audio, MIDI and drum-generator tracks, recording, a mixer with VST3 inserts, VST3 instrument hosting, a MIDI note editor, project files and WAV mixdown. See [docs/STUDIO.md](docs/STUDIO.md).

There is **one shared C++ generation engine**. The VST3 plugin, the application and the command-line tool all link the same code. The same settings and seed give byte-identical MIDI in all three, and the automated tests check this.

## Features

| Area | What you get |
|---|---|
| Studio | Audio, MIDI and drum-generator tracks; audio and MIDI recording with latency compensation; VST3 instruments and up to 8 VST3 effects per track and on the master; mixer with meters; arrangement with snapping, trimming, looping and metronome; MIDI note editor; undo; project folders; offline WAV mixdown; MIDI clip drag-out. Core Audio on macOS; ASIO, WASAPI and DirectSound on Windows. See [docs/STUDIO.md](docs/STUDIO.md) |
| Genres | Heavy, Thrash, Death, Technical Death, Progressive, Metalcore, Deathcore, Black, Power, Groove, Djent, Industrial, Doom, Melodic Death, Grindcore, Hardcore. Each one has its own tempo range, groove vocabulary, blast/kick/fill preferences, ghost-note use, kick consistency and feel (laid-back snare, pushed cymbals) |
| Grooves | Straight, half-time, double-time, thrash skank, d-beat, double bass, gallop, blast, breakdown (riff-locked kicks), djent polymeter, polyrhythm, doom, tom groove |
| Double bass | 16ths, 32nds, 16th and 32nd triplets, gallop and reverse gallop, alternating 8ths, bursts, syncopated (riff-locked), kick+cymbal stabs, variable speed. Feet alternate correctly and each pattern is checked against what the chosen skill level can sustain |
| Blast beats | Traditional, alternate, bomb, gravity (one-handed roll), hyper, kick/snare alternating, snare-led, cymbal-led, hammer, technical combinations. The grid (8ths/16ths/32nds) is picked to be playable at the tempo |
| Fills | Snare rolls, tom runs, kick/snare linear, double-bass fills, 16th, 32nd, triplet, technical (odd groupings), blast transitions, cymbal stabs, progressive, tom combinations, endings. Built from real sticking cells (singles, doubles, paradiddles, six-stroke rolls) and moved around the kit without crossing the arms. Flams and grace notes are included |
| Arrangement | Automatic genre song form or your own timeline: intro, verse, pre-chorus, chorus, bridge, breakdown, solo, interlude, outro, ending. Sections get entry crashes and transition fills sized to the change. A returning chorus is the same part but gets fresh fills |
| Variations | Per section: new variation, heavier, faster, more technical, more double bass, more blasts, change cymbals, more fills, more human, simplify, alternative. The rest of the song is left untouched |
| Drummer physics | Two hands, two feet. Limits for stroke rate, double strokes, gravity rolls, travel time between drums, and the hi-hat foot vs. second kick pedal (with drop-clutch option). Four skill levels: Intermediate, Advanced, Professional, Extreme Technical |
| Humanization | Metric accents, hand and foot balance, fatigue in long double-bass runs, correlated dynamics, groove feel per instrument, shared tempo drift, per-limb drift, and jitter that tightens in fast passages. The Tightness control goes from perfectly quantized to loose. It never reorders strokes or makes the playing sloppy |
| Drum maps | 150 libraries grouped by maker with search: Superior Drummer 3, EZdrummer, SSD5, RS Drums, Bogren Digital, GetGood Drums, MixWave, Kontakt libraries (Studio Drummer, Abbey Road, Butch Vig), BFD3, Addictive Drums, Ugritone, MODO Drum (GM) and more. **Import DAW Map** reads Cubase .drm, Studio One .pitchlist, Reaper and CSV note lists. Every note is editable; maps can be saved, imported/exported and transposed, and each articulation has a test button. Unmapped articulations fall back sensibly |
| MIDI editor | Drum grid with mute/solo, velocity lane, ghost-note display, multi-select, rubber band, move, add/delete, copy/paste, quantize with strength, re-humanize selection, note length, grid resolution, zoom/scroll, undo/redo |
| Mixer | Drum console for the preview sound: 11 channels plus room and master, with HPF, gate, 3-band EQ, compressor, room send, pan, mute/solo/polarity, faders and meters. Includes a **Metal Mix** preset. See [docs/MIXER.md](docs/MIXER.md) |
| Export | Type 0/1, split kick/snare/hi-hat/cymbal/tom tracks, quantized or performed, whole song / section / fill / one instrument group, tempo and meter maps. **Drag and drop** straight into the DAW |
| Sounds | Built-in synthesized metal kit (modal drums, metallic cymbals, room) and **your own samples**: import a folder (auto-mapped by file name), drag files onto drums, velocity layers, round robins, gain/pan/tune/decay, chokes. See [docs/KITS.md](docs/KITS.md) |
| Plugin | Follows the DAW's PPQ position, tempo, tempo changes, time signature, transport and loops. Sends VST3 MIDI out and has a built-in preview kit. 17 automatable parameters. Full state is saved with the DAW project |

## Download

The **Releases** page has the macOS DMG (universal: Apple Silicon and Intel) and the Windows installer (`.exe`, Windows 10/11 x64). Both contain the application and the VST3 plug-in. Builds of every push to `main` are attached to the *macOS DMG* and *Windows installer* workflow runs under **Actions**. Installation: [docs/INSTALL.md](docs/INSTALL.md). Signing status: [docs/SIGNING.md](docs/SIGNING.md). DAW setup for the plug-in: [docs/DAW_GUIDE.md](docs/DAW_GUIDE.md).

## Build from source

Requirements: CMake 3.22+, a C++17 compiler (Xcode 14+, Visual Studio 2022, GCC 11+/Clang 14+). JUCE 8.0.4 is downloaded automatically.

```bash
# Engine, command-line tool and tests only (no JUCE needed)
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure

# VST3 plug-in + the Metalidim application
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DMETALIDIM_BUILD_APP=ON
cmake --build build --config Release --parallel
#   → build/app/Metalidim_artefacts/Release/VST3/Metalidim.vst3
#   → build/app/MetalidimStudio_artefacts/Release/Metalidim(.app/.exe)
# Windows ASIO: add -DMETALIDIM_ASIO_SDK=C:/path/to/asiosdk (Steinberg ASIO SDK)
# Application self-test: Metalidim --self-test [path/to/Metalidim.vst3] [--screenshots DIR]
```

macOS universal binary: add `-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"`. To use a local JUCE checkout: `-DMETALIDIM_JUCE_DIR=/path/to/JUCE`.

## Command line

```bash
metalidim song --genre death --bpm 210 --skill pro --length 200 -o song.mid --project song.mdm --map superior3
metalidim groove --genre black --groove blast --blast-style gravity --bars 8 -o blast.mid
metalidim fill --genre techdeath --fill technical --beats 4 --map ssd5 -o fill.mid
metalidim regen --project song.mdm --section 3 --op heavier -o song.mid
metalidim tab --project song.mdm --section 3 --bars 4        # text drum tab
metalidim analyze song.mid --map superior3 --skill pro        # statistics + playability check
metalidim list genres|grooves|blasts|kicks|fills|maps|ops
```

## Documentation

- [Installation (macOS DMG / Windows installer)](docs/INSTALL.md)
- [The studio: tracks, recording, mixer, plug-ins, projects](docs/STUDIO.md)
- [Code signing and notarization](docs/SIGNING.md)
- [Using Metalidim in Cubase, Nuendo, Studio One, Reaper, Ableton Live, FL Studio](docs/DAW_GUIDE.md)
- [Drum sounds: built-in kit and importing your own samples](docs/KITS.md)
- [Drum maps: sources and verification](docs/MAPPINGS.md)
- [Third-party material](docs/THIRD_PARTY.md)
- [Architecture and generation engine](docs/ARCHITECTURE.md)
- [Testing and validation status](docs/TESTING.md)

## License

Metalidim's own source is © its author; the repository does not yet contain a licence file. JUCE is used under its AGPLv3 licence (or a commercial JUCE licence), and the Windows build includes the Steinberg ASIO SDK under its GPLv3 option. Publishing binaries under those terms means publishing the corresponding source under a compatible licence (AGPLv3 covers both) — or obtaining the commercial JUCE and proprietary ASIO licences. See [docs/THIRD_PARTY.md](docs/THIRD_PARTY.md).
