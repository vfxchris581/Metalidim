# Drum maps

Metalidim generates abstract articulations: kick, snare center/rimshot/sidestick/ghost, hi-hat closed/tight/open/pedal/pedal-splash, ride bow/bell/edge, crash 1/2 (+chokes), china, splash, stack, three rack toms and two floor toms. A drum map turns each one into a MIDI note.

Drum libraries do **not** share a layout, and a single library can differ between kits and versions. Every factory note is therefore editable (**Edit Map…**). You can save a corrected map under *My Maps*, export/import `.mdmap` files, transpose by octaves, and test each articulation.

## Factory maps and their sources

| Map | Source of the notes | Notes |
|---|---|---|
| Superior Drummer 3 | SD3 default map as published by drumverter.com (122-note SD3 map); cross-checked with Toontrack forum maps | Default core-library kit. SDX/EZX kits can be laid out differently; check SD3's *MIDI Mapping Layout* window. Crash chokes and splash are not in the default kit layout, so they are unassigned (chokes are skipped, splash falls back to crash). |
| Steven Slate Drums 5 / 5.5 | SSD5 map as published by drumverter.com | SSD5 kits can be remapped in its *Map* tab. |
| RS Drums (Monarch Kit) | RS Drums Monarch native map as published by drumverter.com | RS Drums libraries also offer a General MIDI preset. If you use it, choose the *General MIDI* map. Ride edge is not mapped, so it falls back to ride bow. |
| General MIDI | GM Level 1 percussion key map | Works with any GM-mode drum instrument. |

In the editor, entries show **verified** when the note comes from the published source above, and **custom** once you edit them. Run `metalidim map show superior3` to print a map.

## Fallbacks

When an articulation has no note, Metalidim uses the closest one the library has: ghost → snare center, rimshot → center, sidestick → rimshot, tight hat → closed hat, pedal splash → pedal, ride edge/bell → ride bow, crash 2 → crash 1, stack → china → crash 2, splash → crash 1, missing toms → neighbouring toms. Crash chokes without a note are not played.

## File format (`.mdmap`)

```json
{
  "format": "metalidim-drum-map", "version": 1,
  "id": "my-sd3-kit", "name": "My SD3 Kit", "channel": 10,
  "notes": { "kick": {"note": 36, "label": "Kick"}, "snare_center": {"note": 38}, "china": {"note": 52} }
}
```
