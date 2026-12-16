# Changelog

## 0.6.0 — Studio One workflow

- Studio One tool set: Arrow (1), Range (2), Split (3), Eraser (4), Paint (5), Mute (6), Bend (7, reserved), Listen (8).
- Studio One layout: tool bar on top, transport at the bottom, Inspector on the left (F4), Editor (F2) and Console (F3) docked at the bottom.
- Studio One key commands for editing, selection, nudging, quantize, zoom, transport, tracks and views; the menus show every shortcut.
- Studio One mouse behaviour: Shift-drag ignores snap, Alt-drag copies, Ctrl/Cmd-click adds to selection, wheel zoom on the ruler, Ctrl/Cmd+wheel track height, event volume handle, fades and trims.
- Generated drums become editable parts automatically when you edit them (or Track > Print Drums to Editable Parts).
- Fix: transport/tool buttons no longer steal the keyboard, so Space and shortcuts always work.

## 0.5.0

- **Live waveforms while recording:** armed tracks show the take growing in red, with the incoming audio waveform drawn as it records.
- **Separate windows** (Window menu or the buttons on each page) for the mixer, the MIDI note editor (*Expand*) and the drum generator (*Pop out*). Each editor window has the track's channel strip.
- **Plug-in inserts on every editing screen:**
  - On the Arrange page, a track inspector shows the selected track's instrument, 8 insert slots, pan, fader and meter.
  - The note editor and the drum generator page have the same strip.
- **Crash-safe plug-in scanning:** each VST3 is scanned in a separate process. A plug-in that crashes, hangs (90 s) or refuses to load while scanning goes on the failed list and no longer takes Metalidim down. This fixes the crash when scanning unregistered plug-ins.
- **Metronome settings:**
  - Volume, 5 built-in sounds (Classic, Woodblock, Hi-hat, Cowbell, Rimshot) and custom accent/beat click samples.
  - Accent on/off, and subdivision (beats, 8ths, triplets, 16ths).
  - Click on play and/or on record.
  - Count-in of 1, 2 or 4 bars before recording (and optionally before play).
- **Tuner for guitar and bass:**
  - Instruments: 6-, 7- and 8-string guitar, 4- and 5-string bass, and chromatic, with common metal tunings (Drop D to Drop A, B standard, F# standard...).
  - Display: note, cents and frequency, with adjustable A4 and input selection.
- **Snapping everywhere:** Snap on/off with grid choices (1/32 to bar, triplets). *Snap to clips* catches clip edges on all tracks, the playhead and the loop points. The note editor has its own Snap switch.
- **Editing tools:**
  - Select, Razor (split; Shift splits all tracks), Pencil (draw MIDI clips), Eraser, Mute and Glue (keys 1-6).
  - Box selection and multi-select.
  - Cut, copy and paste at the playhead; duplicate; delete.
  - Split at the playhead (S / Shift+S), glue (G), clip mute (M), nudge (arrow keys).
  - Audio fade-in/out handles, clip gain (Alt+wheel, +/-3 dB, normalize).

## 0.4.0

- **Metalidim becomes a DAW.** The desktop application replaces the old standalone app. It includes:
  - Track types:
    - **Audio** tracks that record and play audio.
    - **MIDI** tracks with built-in instruments (Basic Synth, Metalidim Drum Kit) or VST3 instruments.
    - **Drum generator** tracks: the full Metalidim generator, locked to the project transport.
  - **Recording:** audio and MIDI recording with latency compensation.
  - **Mixer:** instrument slot, 8 VST3 insert slots per track and on the master, pan, faders and meters.
  - **Arrangement:**
    - clip move, resize, trim, duplicate and delete
    - snap, loop range, metronome
    - file drop-in and MIDI clip drag-out
  - **MIDI note editor** and **undo/redo**.
  - **Files:** project folders (`project.mdaw` + `Audio/`) and offline WAV mixdown.
  - **Hardware:** MIDI output to hardware, Core Audio on macOS, ASIO/WASAPI/DirectSound on Windows.
  - **Convert to MIDI:** generated drums convert to an editable MIDI track.
- **Self-test:** the application tests itself with `Metalidim --self-test`. It checks engine, mixing, recording, project files, export and undo, and hosts the freshly built VST3 plug-in.
- **Installers:** macOS DMG (universal binary, hardened-runtime entitlements, Developer ID signing and notarization when certificates are configured) and Windows installer (Inno Setup: application, VST3, Start menu, `.mdaw` association, uninstaller). Each installer is installed and its self-test run in CI.
- **GitHub Actions:** separate workflows for cross-platform tests, VST3 validation (pluginval and host validation), the macOS DMG and the Windows installer. A release workflow publishes both installers with release notes and build information.
- **Versioning:** one version number for every platform (`VERSION` file).

## 0.3.0 (not released separately)

- Mixing console for the preview kit: 11 drum channels, room return and master, each with HPF, gate, EQ, compressor, room send, pan, mute/solo/polarity, fader and meters. Includes a Metal Mix preset, and settings are saved with the session.
- Red, white, grey and black colour scheme with purple accents; new sliders, knobs and faders.
- 581 skull background artwork behind the main window.
- 150 factory drum maps grouped by maker, with search: Toontrack, Slate, Room Sound (RS Drums, Kurt Ballou, Blasting Room), Bogren Digital, GetGood Drums, MixWave, Native Instruments Kontakt libraries, BFD3, Addictive Drums 2, Ugritone, Odeholm, e-kits and more. IK Multimedia MODO Drum is included as a GM layout (unverified).
- Import DAW Map: Cubase `.drm`, Studio One `.pitchlist`, Reaper note names and CSV are turned into a Metalidim map by drum name.
- Sample auto-mapping recognises more hat-pedal and ride-crash names.

## 0.2.0
- Rebuilt built-in kit: modal synthesis (pitch-swept kick with beater click, tuned snare shell modes + snare wires, rimshot/ghost/cross-stick, inharmonic toms), metallic hi-hats, partial-cloud cymbals, chokes, room ambience, measured mix balance, output safety limiter.
- Sample kits: import a folder auto-mapped by file name, drag-and-drop samples per drum, velocity layers, round robins, gain/pan/tune/decay, FLAC/WAV/AIFF, `.mdmkit` files, saved in DAW state.

## 0.1.0
- Shared generation engine: 16 genres, 13 groove styles, 10 blast styles, 12 double-bass patterns, 13 fill styles, auto arrangement, 11 variation operations, physical drummer model with 4 skill levels, humanization.
- Drum maps: Superior Drummer 3, SSD5, RS Drums (Monarch), General MIDI. Editable, with import/export.
- VST3 plugin + standalone app (JUCE): host-synced MIDI output, preview kit, drag and drop, MIDI editor, arrangement timeline, section inspector, mapping editor, presets, state saving, automation.
- Command-line tool, unit/integration/plugin tests, CI builds for macOS/Windows/Linux with pluginval.
