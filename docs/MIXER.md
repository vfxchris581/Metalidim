# Mixer

Press **Mixer** in the top bar to open the console. It mixes Metalidim's own preview sound: the built-in kit or your sample kit. The MIDI that Metalidim sends to your drum library (MIDI out, drag and drop, export) is not affected by it.

## Channels

Kick, Snare, Hi-Hat, Tom 1–3, Floor 1–2, Ride, Crash (crashes and splash), China/FX (china and stack), then the Room return and the Master.

![Mixer](mixer.png)

## Each input channel

Signal order: polarity → high-pass → gate → EQ → compressor → fader and pan. The room send is taken after the fader.

| Control | What it does |
|---|---|
| Ø | Polarity invert |
| HPF | 12 dB/oct high-pass, 20 Hz (off) to 1 kHz |
| Gate | Threshold (-80 dB = off), 0.1 ms attack, 30 ms hold, 80 ms release |
| Low / High | Shelves at 100 Hz and 8 kHz, ±15 dB |
| Mid / Freq | Bell, ±15 dB, 100 Hz–10 kHz |
| Comp | One knob: lowers the threshold (to -30 dB) and raises the ratio (2:1 to 6:1), with automatic make-up gain. The purple bar on the meter shows gain reduction |
| Room | Post-fader send to the room reverb |
| Pan, M, S | Balance, mute, solo (solo-in-place; the room return stays audible) |
| Fader | -inf to +12 dB, with a peak meter, peak hold and clip light |

## Room and master

- **Room:** size, damping, HPF, low/high shelves, pan and fader. The kit editor's **Built-in room** slider is the same control as this fader.
- **Master:** **Glue** bus compressor (2.5:1, 10 ms attack, 150 ms release), master fader, then the output limiter.

## Presets and saving

- **Reset** gives a flat console.
- **Metal Mix** is a starting point: gated and compressed kick, snare and toms; scooped mids; brighter attack; high-passed cymbals; a bigger room; bus glue.
- Every setting is saved with the DAW project and the standalone session.
- Double-click any control to reset it.
