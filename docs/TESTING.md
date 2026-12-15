# Testing and validation

## Automated (runs in CI on macOS, Windows and Linux)

| Suite | What it checks |
|---|---|
| `metalidim_unit_tests` | Ids and enums, deterministic RNG, meters, JSON, physical model (foot splitting, two-hand limit, hat/foot rule, user notes protected, no triple strokes), humanizer (quantized at tightness 1, bounded offsets, laid-back snare, deterministic), drum maps (verified notes, fallbacks, JSON round trip, conflicts), MIDI (type 0/1 round trip, split tracks, ranges, tempo changes, malformed files, import), projects/presets/maps (round trip, clamping), editing operations |
| `metalidim_integration_tests` | 192 full songs (16 genres × 4 skills × 3 seeds) plus tempo extremes, 10 meters, kit variants (single pedal, small kit, no china/stack, clutch). For **every** section: inside its bounds, no duplicate notes, valid velocities, quiet ghosts, only kit pieces that exist, no closed hats under left-foot kicks, physically playable on the grid **and** after humanization. Also every groove × skill × tempo, every blast/kick/fill style, style signatures (traditional blast alternation, hammer unison, gravity rate, continuous 16ths alternate feet, 32nds need skill, gallop figure, skank, half-time snare on 3, djent polymeter, polyrhythm grouping, fill stickings without arm crossing, ghost notes), determinism, arrangement form, variations that leave other sections untouched |
| `MetalidimPluginTests` | The real plugin processor and editor, headless: internal playback emits the song's notes with sample-accurate timing (< 1 ms); host sync starts at the DAW position, follows tempo changes and stops with the transport; section looping; state save/restore gives byte-identical MIDI and restores map, mute and automation; corrupt state is ignored; plugin output matches the shared engine exactly; editor renders |
| `MetalidimPluginTests` (sounds) | Every built-in drum sounds, decays, stays finite and bounded; closed hat chokes open hat; sample-folder import with real WAV files; velocity-layer selection; round robins never repeat and all are used; fallbacks (ghost → snare); built-in kit fills gaps; per-drum gain; kit restored from DAW state; missing files reported; `.mdmkit` round trip; kit editor renders |
| CLI tests | Generate a song, regenerate a section, export a fill with the SSD5 map, validate a map |
| **pluginval** (strictness 5) | Tracktion's plugin validator runs on the built VST3 on every platform: scanning, instantiation, state save/load, parameters, buses, processing at many sample rates and block sizes, threading |

Run locally: `ctest --test-dir build -C Release --output-on-failure`.

## Not yet verified by a person

These have **not** been checked by hand yet. They need someone with the software:

- Loading the VST3 in Cubase, Nuendo, Studio One, Reaper, Ableton Live and FL Studio and checking each DAW's MIDI-out routing (described in [DAW_GUIDE.md](DAW_GUIDE.md)).
- Playing the exported MIDI through the actual Superior Drummer 3, SSD5 and RS Drums libraries. The note maps come from published maps (see [MAPPINGS.md](MAPPINGS.md)), but kit-specific layouts can differ.
- Listening tests of the musical result by drummers/producers.

### Manual DAW checklist
1. Plugin scans and loads; editor opens and resizes.
2. Generate a song; *Follow DAW* playback is in time at 2–3 tempos and after a tempo change.
3. Route MIDI out into the drum library; every articulation's **Test** button hits the right sound (fix the map if not, then save it).
4. Drag *Whole song*, *Selected section*, *Fill* and *Kick only* into the arrangement; split-track drop.
5. Save the DAW project, close, reopen: same song, map and settings.
6. Automate *Intensity*, regenerate a section, undo/redo.
