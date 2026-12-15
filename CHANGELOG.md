# Changelog

## 0.3.0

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
