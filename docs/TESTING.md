# Testing and validation

## Automated (runs in CI on macOS, Windows and Linux)

| Suite | What it checks |
|---|---|
| `metalidim_unit_tests` | Ids and enums, deterministic RNG, meters, JSON, physical model (foot splitting, two-hand limit, hat/foot rule, user notes protected, no triple strokes), humanizer (quantized at tightness 1, bounded offsets, laid-back snare, deterministic), drum maps (verified notes, fallbacks, JSON round trip, conflicts), MIDI (type 0/1 round trip, split tracks, ranges, tempo changes, malformed files, import), projects/presets/maps (round trip, clamping), editing operations |
| `metalidim_integration_tests` | 192 full songs (16 genres × 4 skills × 3 seeds) plus tempo extremes, 10 meters, kit variants (single pedal, small kit, no china/stack, clutch). For **every** section: inside its bounds, no duplicate notes, valid velocities, quiet ghosts, only kit pieces that exist, no closed hats under left-foot kicks, physically playable on the grid **and** after humanization. Also every groove × skill × tempo, every blast/kick/fill style, style signatures (traditional blast alternation, hammer unison, gravity rate, continuous 16ths alternate feet, 32nds need skill, gallop figure, skank, half-time snare on 3, djent polymeter, polyrhythm grouping, fill stickings without arm crossing, ghost notes), determinism, arrangement form, variations that leave other sections untouched |
| `MetalidimPluginTests` | The real plugin processor and editor, headless: internal playback emits the song's notes with sample-accurate timing (< 1 ms); host sync starts at the DAW position, follows tempo changes and stops with the transport; section looping; state save/restore gives byte-identical MIDI and restores map, mute and automation; corrupt state is ignored; plugin output matches the shared engine exactly; editor renders |
| `MetalidimPluginTests` (sounds) | Every built-in drum sounds, decays, stays finite and bounded; closed hat chokes open hat; sample-folder import with real WAV files; velocity-layer selection; round robins never repeat and all are used; fallbacks (ghost → snare); built-in kit fills gaps; per-drum gain; kit restored from DAW state; missing files reported; `.mdmkit` round trip; kit editor renders |
| **Studio self-test** (`Metalidim --self-test`) | The application itself, headless:<br>• **Instruments and clips:** MIDI clips play through instruments and notes end; audio clips play at their position; tempo-correct clip lengths.<br>• **Mixing:** track fader, pan, mute, solo, master fader; loop wrap; undo/redo.<br>• **Recording:** audio recording through the device callback writes a WAV with the input data at the right position; MIDI recording.<br>• **Drum generator:** plays in sync and drives an instrument; converts to a MIDI clip; MIDI drag-out file.<br>• **Files:** project save/open round trip (tracks, clips, notes, audio, mixer, generator); audio collected in the project; offline WAV mixdown.<br>• **UI:** screenshots of every page.<br>• **VST3 host validation:** given a .vst3 path it scans and instantiates the plug-in, sends MIDI in, checks MIDI out and audio, saves/restores state, opens and closes the editor, and runs the plug-in as a track instrument in the engine. |
| **Installer tests** | macOS: the DMG is mounted, the app and VST3 copied out and the self-test run from there; the binary is checked to contain arm64 and x86_64. Windows: the installer is run silently, files and the `.mdaw` association are checked, the installed app's self-test runs against the installed VST3, then the uninstaller removes everything |
| CLI tests | Generate a song, regenerate a section, export a fill with the SSD5 map, validate a map |
| **pluginval** (strictness 5) | Tracktion's plugin validator runs on the built VST3 on every platform: scanning, instantiation, state save/load, parameters, buses, processing at many sample rates and block sizes, threading |

Run locally: `ctest --test-dir build -C Release --output-on-failure`.

CI workflows: *Cross-platform tests* (engine on all three platforms, full app tests on Linux), *VST3 validation* (pluginval + host validation on all three), *macOS DMG* and *Windows installer* (full ctest, then the installer tests above).

## Not yet verified by a person

These have **not** been checked by hand yet. They need someone with the software:

- Loading the VST3 in Cubase, Nuendo, Studio One, Reaper, Ableton Live and FL Studio and checking each DAW's MIDI-out routing (described in [DAW_GUIDE.md](DAW_GUIDE.md)).
- Playing the exported MIDI through the actual Superior Drummer 3, SSD5 and RS Drums libraries. The note maps come from published maps (see [MAPPINGS.md](MAPPINGS.md)), but kit-specific layouts can differ.
- Listening tests of the musical result by drummers/producers.
- Studio with real hardware: recording latency on actual interfaces (ASIO and Core Audio), MIDI keyboards/e-kits, and third-party VST3 plug-ins (Superior Drummer 3, SSD5, amp simulators). The CI machines have no audio interfaces, so the device path is tested by calling the audio callback directly.

### Manual DAW checklist
1. Plugin scans and loads; editor opens and resizes.
2. Generate a song; *Follow DAW* playback is in time at 2–3 tempos and after a tempo change.
3. Route MIDI out into the drum library; every articulation's **Test** button hits the right sound (fix the map if not, then save it).
4. Drag *Whole song*, *Selected section*, *Fill* and *Kick only* into the arrangement; split-track drop.
5. Save the DAW project, close, reopen: same song, map and settings.
6. Automate *Intensity*, regenerate a section, undo/redo.
