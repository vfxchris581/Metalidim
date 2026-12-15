# Drum sounds: built-in kit and your own samples

Metalidim can play its drums through its own audio output in two ways (top bar → **Sound** and the kit menu):

1. **Built-in kit.** A synthesized metal kit, so you hear something with no setup. The kick has a pitch-swept body, beater click and saturation. The snare uses tuned shell modes plus filtered snare-wire noise, with separate rimshot, ghost and cross-stick sounds. Toms use inharmonic partials with pitch bend, hi-hats a metallic oscillator bank, and cymbals dense inharmonic partials with shaped noise. A small room sits on top (*Built-in room* in the kit editor). It is synthesis, not recordings.
2. **Your sample kit.** Any WAV, AIFF or FLAC one-shots: your own recordings, a sample pack, or one-shots exported from a drum library. Supports velocity layers, round robins and per-drum gain/pan/tune/decay.

To drive Superior Drummer 3 / SSD5 / RS Drums themselves, use **MIDI out** or drag and drop (see [DAW_GUIDE.md](DAW_GUIDE.md)). Sample kits are for when you want Metalidim to make the sound itself.

## Importing samples

**A whole folder:** kit menu → *Import sample folder…*. Metalidim scans the folder and all sub-folders and maps files by name and folder. Anything it doesn't recognise is listed so you can assign it by hand.

**Per drum:** *Kit…* opens the kit editor. Drag audio files onto a drum's row, or use *Samples…* on that row. Several files become velocity layers and/or round robins according to their names.

Then *Save Kit* stores a `.mdmkit` file in your *Kits* folder (it appears in the kit menu). Sample paths are stored relative to the kit file, so you can move the folder with its samples.

## How names are recognised

Matching is case-insensitive and also works on CamelCase and on the parent folder name (`Toms/Floor/hit 1.wav`).

| Drum | Words that identify it |
|---|---|
| Kick | kick, kik, bd, bass drum |
| Snare | snare, snr, sn, sd · rim / rimshot → rimshot · side / sidestick / xstick / cross → cross-stick · ghost → ghost |
| Hi-hat | hihat, hi hat, hh, hat · open / half / loose → open · pedal / foot / chick → pedal · splash → pedal splash · tight → tight · otherwise closed |
| Ride | ride · bell / cup → bell · edge / crash → edge · otherwise bow |
| Crash | crash + number (1 / 2) or left / right · choke / mute / grab → choke |
| China, Splash, Stack | china / chinese, splash (without "hat"), stack / stax |
| Toms | tom 1–3 / rack tom → rack toms; tom 4–5 → floor toms; floor / ft + number → floor toms; high / mid / low tom |

**Velocity layers:** `v3`, `vel 3`, `velocity 3`, `layer 3`, or dynamics words (`soft`, `medium`, `hard`, `pp`, `mf`, `ff`). Layers are spread evenly over velocities 1–127, softest first.
**Round robins:** `rr2`, `alt 2`, `var 2`, or a plain trailing number (`Snare_03.wav`). Metalidim never plays the same round robin twice in a row.

Example: `Snare Rim v3 rr2.wav` → snare rimshot, velocity layer 3, round robin 2.

## Fallbacks

Drums your kit has no samples for use the closest sample you do have (ghost → snare, tight hat → closed hat, ride bell → ride bow, crash 2 → crash 1, …). With *Fill missing drums with the built-in kit* on, anything still missing plays the built-in sound. A closed or pedal hi-hat chokes a ringing open hat, and crash chokes mute their crash.

## Where kits are saved

| | macOS | Windows |
|---|---|---|
| Kits (`.mdmkit`) | `~/Library/Application Support/Metalidim/Kits` | `%APPDATA%\Metalidim\Kits` |

The DAW project and Metalidim projects remember which kit you used, with full sample paths. If you move the samples later, open the `.mdmkit` from its new place.
