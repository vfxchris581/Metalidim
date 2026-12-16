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

While recording, every armed track shows the take as a red region growing with the playhead. Audio tracks draw the incoming waveform live.

### Metronome and count-in

Open the **▾** button next to **Click** (or *Options > Metronome Settings*):

- **Sound:** Classic, Woodblock, Hi-hat, Cowbell, Rimshot, or your own accent and beat samples (short WAV/AIFF/FLAC files).
- **Volume**, and accent on the first beat of the bar.
- **Subdivision:** beats, 8ths, triplets or 16ths.
- **When it clicks:** while playing, while recording, or both.
- **Count-in:** 1, 2 or 4 bars before recording starts, and optionally before playback. The position display shows `COUNT-IN 1 / 2`. The count-in itself is not recorded.

### Tuner

The **Tuner** button opens a tuner for guitar (6, 7 or 8 strings) and bass (4 or 5 strings), or chromatic.

- **Tunings:** E standard, Drop D, Eb, D, Drop C#, Drop C, C, Drop B, B standard, Drop A, plus 7-string, 8-string and bass tunings.
- **Display:** the note, how many cents sharp or flat, the frequency, and which string you are nearest to.
- **Settings:** choose the input your instrument is plugged into and the reference pitch (A4 = 430-450 Hz).

### Steps

1. Choose your interface in **Audio...** (Options > Audio / MIDI Settings). On Windows, pick **ASIO** for the lowest latency, or Windows Audio (WASAPI). On macOS, Core Audio.
2. Audio track: **≡ > Record input** to select the input; press **R** on the track. Press **I** to hear the input.
3. MIDI track: enable your keyboard under *Active MIDI inputs* in the audio settings; press **R** on the track.
4. Press **Rec** (or the **R** key). Recording starts at the playhead. Press **Stop** to finish.

Recorded audio is written as 24-bit WAV files into the project's `Audio` folder. Takes are shifted by the interface's reported input + output latency so they line up with what you heard. MIDI takes are compensated for the output latency.

## Editing tools and snapping

The toolbar above the tracks has the tools, which you can also pick with keys **1-6**:

| Tool | Click | Shift / drag |
|---|---|---|
| **Select** | select, move, resize/trim edges, fade handles on selected audio clips | Shift/Ctrl-click adds to the selection; drag on empty space draws a selection box |
| **Razor** | splits the clip at the grid position | Shift-click splits every track |
| **Pencil** | on a MIDI clip: edit its notes | drag on a MIDI or drum track to draw a new clip |
| **Eraser** | deletes the clip | |
| **Mute** | mutes / unmutes the clip | |
| **Glue** | joins the clip with the next one (or every selected clip on that track) | |

- **Snap:** snaps to the chosen grid (1/32 to a bar, or triplets) on every track. Hold **Alt** while dragging to move freely.
- **Snap to clips:** catches the edges of clips on all tracks, the playhead and the loop points. A purple line shows what it snapped to.

| Shortcut | Command |
|---|---|
| S | Split selected clips at the playhead (Shift+S: split all tracks) |
| G / M | Glue / mute the selected clips |
| Ctrl/Cmd+X, C, V | Cut, copy, paste at the playhead onto the selected track |
| Ctrl/Cmd+D | Duplicate |
| Ctrl/Cmd+A | Select all clips |
| Delete | Delete the selected clips |
| Left / Right arrows | Nudge the selection by one grid step |

**Audio clip gain:** Alt + mouse wheel, or right-click > Clip gain (+3 dB, -3 dB, normalize to -1 dBFS, reset).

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

## Windows and channel strips

- **Mixer:** *Pop out* (or *Window > Mixer Window*) opens it in its own window, for example on a second screen.
- **Note editor:** **Expand** opens it in a large window with the track's channel strip.
- **Drum generator:** **Pop out** on the Drum Generator page opens it in its own window, with the drum track's channel strip.
- **Plug-ins from every editing screen:**
  - The **Inspector** (Arrange toolbar) shows the selected track's instrument, inserts, pan and fader.
  - The note editor and the drum generator page show the same strip on the right.

## Mixer and plug-ins

![Mixer](studio-mixer.png)

- **Find plug-ins:** **Options > Plugin Manager**, then *Options > Scan for new or updated VST3 plug-ins*. Each plug-in is scanned in a separate process. A plug-in that crashes, hangs for 90 seconds or will not load (unregistered or broken plug-ins often do) is listed as failed and skipped. Metalidim keeps running. To try such a plug-in again, remove it from the failed list in the Plugin Manager.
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

## Studio One key commands and mouse

| Action | Key |
|---|---|
| Tools: Arrow / Range / Split / Eraser / Paint / Mute / Bend / Listen | 1 – 8 |
| Start/stop · Start · Stop · Record | Space · Enter · Num 0 · Num * |
| Loop · Loop selection · Locate selection · Return to zero · Click | / · P · L · , · C |
| Split at cursor · Split range · Split loop | Alt+X · Ctrl+Alt+X · Ctrl+Shift+X |
| Duplicate · Merge · Mute events · Delete time | D · G · Shift+M · Ctrl+Alt+D |
| Paste at original position · Move to cursor | Ctrl+Shift+V · Ctrl+L |
| Deselect all · Invert · Select in loop | Ctrl+D · Ctrl+I · Alt+L |
| Quantize · Quantize 50% | Q · Alt+Q |
| Nudge · Nudge bar | Alt+←/→ · Ctrl+Alt+←/→ |
| Zoom in/out · Vertical · Full · Loop · Selection | E/W · Shift+E/W · Alt+Z · Shift+L · Shift+S |
| Snap · Autoscroll | N · F |
| Add track · Remove track · Mute/Solo/Arm/Monitor | T · Shift+T · M/S/R/U |
| Editor · Console · Inspector · Detached | F2 · F3 · F4 · Ctrl+F2/F3 |
| Mixdown · Import · Save as | Ctrl+E · Ctrl+Shift+O · Ctrl+Alt+S |

Mouse: Shift-drag ignores snap; Alt-drag copies; Ctrl/Cmd-click adds to the selection; Alt-click with Split cuts all tracks; wheel on the ruler or Alt+wheel zooms; Ctrl/Cmd+wheel changes track height; Shift+wheel scrolls.
