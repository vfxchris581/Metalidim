# Using Metalidim in your DAW

There are three ways to get Metalidim's drums into a DAW. Choose per project:

1. **Drag and drop (works in every DAW).** Use the **Drag MIDI** handle at the bottom right to drop the whole song, the selected section, its fill, or one instrument group (e.g. only the kick for a double-bass track) onto a MIDI or instrument track. With *Split tracks*, a type-1 file with separate kick/snare/hi-hat/cymbal/tom tracks is dropped. Most DAWs create one track per MIDI track when you drop that onto an empty area.
2. **Live MIDI output.** Metalidim plays the part in sync with the DAW transport and sends it as VST3 MIDI output to your drum library's track. Turn on *Follow DAW* and *MIDI out*.
3. **Built-in preview kit.** Metalidim also outputs audio from a simple synthesized kit for quick auditioning. Turn off *Preview kit* when your real drum library is playing.

**Sync behaviour.** With *Follow DAW* on, song bar 1 lines up with the DAW's bar 1 (PPQ 0). The part follows the DAW's tempo, tempo changes, loop and locate, and Metalidim adopts the DAW's tempo and time signature for generation, so physical limits and humanization match the real tempo. With *Loop section* on, the selected section repeats against the DAW timeline, which is handy for writing a riff over one part.

**Choose the matching drum map** in the top bar (Superior Drummer 3, SSD5, RS Drums, General MIDI or your own). Drag/drop and export use the same map.

> Note: these per-DAW routing steps describe each DAW's standard VST3 MIDI-routing features. The plugin itself is validated automatically with pluginval (see [TESTING.md](TESTING.md)). Exact menu names change between DAW versions; if live MIDI routing is not available in yours, drag and drop always works.

## Cubase / Nuendo
1. Add Metalidim as an **instrument track**.
2. Add your drum library (Superior Drummer 3, SSD5, …) on a second instrument track.
3. Set that track's **MIDI input** to *Metalidim – MIDI Out* and enable monitoring (or record-enable it to record the MIDI).
4. Optional: load a Cubase drum map so the editor shows drum names. The Metalidim maps match the libraries' default note layouts.

## Studio One
1. Add Metalidim and your drum library as instruments on separate tracks.
2. On the drum library's track, choose Metalidim as the **input** (instrument MIDI output routing) and enable monitoring.
3. If your Studio One version does not list plugin MIDI outputs, use drag and drop.

## Reaper
1. Put Metalidim on track 1 and the drum library on track 2.
2. In track 1's **Routing**, add a send to track 2 with *MIDI: All → All* (audio send off if you do not want the preview kit).
3. Press play. Reaper's tempo map and loop are followed.

## Ableton Live
Ableton Live's support for MIDI coming out of a plugin is limited. The reliable workflow is:
1. Load Metalidim on a MIDI track and generate.
2. Drag MIDI from Metalidim's **Drag MIDI** handle onto a MIDI track that holds your drum instrument (a type-1 split drop creates several clips/tracks).
3. Use the preview kit or MIDI-out routing for auditioning if your Live version allows routing *MIDI From* the Metalidim track.

## FL Studio
1. Load Metalidim in a Channel. In the plugin wrapper's **settings** (gear icon), set a **MIDI output port**, e.g. 10.
2. Load your drum library and set its **MIDI input port** to the same number.
3. Or drag MIDI from Metalidim onto the Playlist / Piano roll.

## The Metalidim application
The application has the drum generator built in: add a **drum generator track** and, if you like, load Superior Drummer 3, SSD5 or another VST3 drum instrument on it (see [STUDIO.md](STUDIO.md)). To drive an external program or hardware instead, choose **Options > MIDI Output** (IAC Driver on macOS, loopMIDI on Windows, or a hardware port) and turn on *Send MIDI to the MIDI output* in the track's ≡ menu.

## Saving
Everything is saved inside the DAW project: the generated song, your edits, the drum map, mute/solo, sync options and parameters. Projects can also be saved as `.mdm` files (Project menu) and opened in the plugin or on the Drum Generator page of the application.

## Automation
These parameters are automatable: intensity, groove complexity, technical difficulty, double bass, blast beats, snare complexity, cymbal activity, tom activity, fill frequency/length/intensity/complexity, humanization, tightness, velocity variation, timing variation, preview-kit volume. Automation changes the settings for the **next** generation or variation. It never rewrites a part while it is playing.
