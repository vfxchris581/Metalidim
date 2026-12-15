# Architecture

```
engine/            Shared C++17 generation engine (no JUCE, no dependencies)
  include/metalidim/
    Types.h        articulations, kit pieces, limbs, hits, skill limits, kit config
    Params.h       genres, sections, groove/blast/kick/fill styles, controls, settings
    Genre.h        per-genre knowledge (tempo, vocabulary weights, feel, song form)
    Meter.h        pulses/backbeats/half-time for any meter (7/8 = 2+2+3, 6/8, 12/8, …)
    Song.h         song model + Generator API (arrange, generate, variations, flatten)
    Performance.h  physical drummer model (enforce + analyze)
    Humanizer.h    velocity and micro-timing
    DrumMap.h      editable library mappings + fallbacks
    Midi.h         SMF type 0/1 writer and strict reader
    Project.h      .mdm projects, .mdmpreset presets, .mdmap maps (JSON)
    Editing.h      note-editing operations used by the MIDI editor
    Analysis.h     statistics, playability check, text tabs
  src/             Groove.cpp, DoubleBass.cpp, Blast.cpp, Fill.cpp, Generator.cpp, ...
cli/               metalidim command-line tool
app/               JUCE plugin project: VST3 + Standalone from the same AudioProcessor
tests/             unit + integration tests (engine)
app/tests/         headless plugin tests (real processor and editor)
```

## Generation pipeline (per section)

1. **Resolve the section style** deterministically from the section seed: groove, blast type, kick pattern, cymbal voice and rate, backbeat articulation, crash pairing, ghost density, and a **riff motif** (a 16th-note rhythm that breakdown, djent, syncopated and groove kicks lock to). Neighbouring sections can be resolved the same way, so a transition can, for example, build into a blast.
2. **Render bars.** Each bar gets a phrase role (main / varied / 4-bar / 8-bar). A fill plan sizes fills by phrase position and by the next section, then the groove renderer writes the bar up to the fill and the fill renderer writes the rest. Crashes land on section entries, after fills, and on 8-bar phrases in busy parts.
3. **Foot/hat decision.** If closed hats and left-foot kicks meet, the section either moves those kicks to the right foot (when one foot can manage them) or rides the ride for the whole part, the way a drummer would. Hats never flip back and forth note by note.
4. **Physical enforcement.** Duplicates are merged, at most one stroke per limb at a time, two hands and two feet. Per-limb stroke rates come from the skill level, doubles are limited (no triple strokes above single speed), gravity rolls have their own limit, and moving between distant drums takes time. Hat pedal vs second kick pedal is handled. Strokes are re-stuck to the other limb when it is free, otherwise the lower-priority note is dropped. User-edited notes are never removed.
5. **Humanization** (see below).

Every random choice uses a platform-independent xoshiro256** generator (no `std::` distributions), so a seed reproduces the same part on every OS and compiler.

## Humanization model

- **Velocity**: intensity gain; metric accents; weaker left hand off accents; lead-foot balance; slow correlated dynamic drift per limb; fatigue in long double-bass runs, shaped by skill; genre kick consistency (death metal kicks are much flatter than doom kicks); ghost notes kept in the 22–58 range.
- **Timing**: groove feel per instrument (snare lay-back, cymbal push, rushed fills), a shared tempo drift (one internal clock for the whole drummer) plus per-limb drift and jitter. Jitter tightens in fast streams. The amount scales with skill and Tightness (1 = exact grid). Strokes on one limb keep their order and at least half their written spacing. Flams get 16–30 ms grace spacing.

## Plugin / standalone

`MetalidimProcessor` (app/src/PluginProcessor.*) is the only processor class; JUCE wraps it as a VST3 and as a standalone app. The editor and the audio thread talk through:
- `AppState`: the song, map, undo history, mute/solo (message thread).
- `PlaybackData`: an immutable, pre-mapped event list swapped with `std::atomic_store`, so the audio thread never locks or allocates.
- Playback follows the host's PPQ position (tempo changes and loops come for free) or an internal transport with a fractional-tick clock (sample-accurate, no drift).
- State: JSON (project + map + options + parameter tree) in `getStateInformation`.

## The studio (app/daw)

| File | Role |
|---|---|
| `DawTypes.h` | Project model: tracks, clips (audio/MIDI), devices (VST3 or built-in), per-track runtime state |
| `Session.*` | All edits, undo/redo (copy-on-write project snapshots), recording, project save/open (`project.mdaw` JSON + `Audio/`), mixdown export, MIDI output |
| `DawEngine.*` | Real-time engine: audio device callback and the play head for every hosted plugin. Per block and per loop segment it does the following for each track: <br>• renders clips<br>• adds live input<br>• runs the drum generator (a `MetalidimProcessor`, the same class as the plug-in)<br>• runs the instrument and the inserts<br>• applies fader and pan<br>• updates the meters<br>Then it handles the master inserts and the metronome. The message thread publishes immutable snapshots, which the audio thread picks up atomically. Retired snapshots are freed on the message thread, so plugins are never destroyed on the audio thread |
| `PluginHost.*` | VST3 scanning (`KnownPluginList`, crash-safe), instantiation with stereo main buses, menus |
| `BuiltinInstruments.*` | Basic Synth and the GM-mapped Metalidim Drum Kit |
| `ArrangeView.*`, `PianoRoll.*`, `MixerPanel.*`, `MainComponent.*` | UI |
| `SelfTest.cpp` | `--self-test`: the application's own test suite (CI) |
