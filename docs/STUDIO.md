# Metalidim Studio (the desktop application)

The Metalidim application is a DAW built around the drum generator. It records and mixes audio and MIDI, hosts VST3 instruments and effects, and plays the generated drums in sync with everything else. The same drum generator is also available as a VST3 plug-in for other DAWs.

![Arrangement](studio-arrange.png)

## Pages

- **Arrange:** tracks, clips, the ruler and the loop range. Double-click a MIDI clip to edit its notes.
- **Mixer:** one strip per track plus the master, with instrument slot, inserts, pan, fader and meters.
- **Drum Generator:** the full Metalidim drum generator for the selected drum track: song structure, styles, variations, drum grid, drum maps, kit and drum mixer.

## Tracks

| Type | What it plays | Instrument |
|---|---|---|
| Audio | Audio clips; records from your audio interface | none (use inserts for amps and effects) |
| MIDI | MIDI clips; records from your MIDI keyboard or e-kit | Built-in *Basic Synth* or *Metalidim Drum Kit* (General MIDI notes), or any VST3 instrument |
| Drum generator | The generated drum song, locked to the project tempo and transport, plus any MIDI clips | Metalidim's own kit (built-in or your samples) by default, or a VST3 drum instrument such as Superior Drummer 3, SSD5, RS Drums or GetGood Drums |

When a VST3 instrument is chosen for a drum track, the generator's MIDI drives it using the drum map selected on the Drum Generator page (MIDI map). **Track > Convert Generated Drums to MIDI Track** copies the whole song to an editable MIDI clip and mutes the generator track.

Track header buttons: **M** mute, **S** solo, **R** arm for recording, **I** input monitoring, **GEN** drum generator on/off. The **≡** button opens the track menu: record input channel (mono or stereo pair), send MIDI to the MIDI output, move and delete.

## Recording

1. Choose your interface in **Audio...** (Options > Audio / MIDI Settings). On Windows, pick **ASIO** for the lowest latency, or Windows Audio (WASAPI). On macOS, Core Audio.
2. Audio track: **≡ > Record input** to select the input; press **R** on the track. Press **I** to hear the input.
3. MIDI track: enable your keyboard under *Active MIDI inputs* in the audio settings; press **R** on the track.
4. Press **Rec** (or the **R** key). Recording starts at the playhead. Press **Stop** to finish.

Recorded audio is written as 24-bit WAV files into the project's `Audio` folder. Takes are shifted by the interface's reported input + output latency so they line up with what you heard. MIDI takes are compensated for the output latency.

## Clips

- **Move:** drag (snaps to the grid; hold Shift for free movement). Drag onto another track of the same kind to move it there.
- **Length:** drag the right edge. Drag the left edge of an audio clip to trim its start.
- **Edit:** Delete removes a clip; Ctrl/Cmd+D duplicates it. Right-click for more.
- **Drag out:** drag a MIDI clip out of the window to drop it as a `.mid` file into a folder or another program.
- **Import:** drop WAV, AIFF, FLAC, MP3, Ogg or MIDI files onto the arrangement, or use File > Import. Audio at another sample rate is converted when loaded.

## MIDI note editor

![Piano roll](studio-piano-roll.png)

| Action | How |
|---|---|
| Add a note | Click |
| Move or resize | Drag the note, or drag its right edge to resize |
| Delete | Right-click or double-click a note |
| Select | Shift-drag a box. Ctrl/Cmd+A selects everything; Delete removes the selection |
| Quantize | Press **Q** to quantize the selection to the grid |
| Velocity | Drag in the velocity lane, or use the mouse wheel over a note |
| Hear a note | Click a key |

Drum tracks and the Metalidim Drum Kit show General MIDI drum names on the keys.

## Mixer and plug-ins

![Mixer](studio-mixer.png)

- **Find plug-ins:** **Options > Plugin Manager**, then *Options > Scan for new or updated VST3 plug-ins*. Plug-ins that crash during the scan are skipped next time.
- **Instruments:** click a strip's instrument slot or a track header's instrument button.
- **Effects:** each track and the master have up to 8 insert slots. Click **+ Insert** to add a VST3 effect. Click a filled slot to open its editor, bypass, replace or remove it.
- **Stereo routing:** plug-ins are loaded with stereo main buses; extra outputs and side-chains are not routed.

## Project files

- **Saving:** **File > Save** writes a project folder containing `project.mdaw` and an `Audio` folder. Imported audio is copied into the folder, so the project can be moved to another computer.
- **What is stored:** plug-in states, the drum generator, the mixer, clips and notes.
- **Missing plug-ins:** if a plug-in is missing when you open a project, the project still opens. The plug-in's settings are kept and written back when you save.
- **Default location:** projects go in `Documents/Metalidim Projects` unless you choose another folder.

## Mixdown

**File > Export Mixdown (WAV)** renders the whole project (all clips and the generated drums, plus 2 seconds of tail) offline to a 24-bit stereo WAV at the current sample rate. Plug-ins are told it is an offline render.

## Keyboard

Space play/pause · R record · L loop · C metronome · Home start · Ctrl/Cmd+Z undo · Ctrl/Cmd+Shift+Z / Ctrl+Y redo · Ctrl/Cmd+S save · Ctrl/Cmd+O open · Ctrl/Cmd+N new.

## Current limits

- One tempo and time signature per project. The drum generator's per-section tempos apply only when it plays as a plug-in in another DAW.
- No plug-in delay compensation.
- No automation lanes.
- No time-stretching: changing the tempo moves audio clips but does not stretch them.
- Plug-in formats: VST3 only. Audio Units are not hosted.
