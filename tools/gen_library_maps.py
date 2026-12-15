#!/usr/bin/env python3
"""Generate Metalidim drum maps from the Drumverter engine catalog.

Source: https://github.com/nullcrimson/remidi (MIT License, (c) 2026 nullcrimson), engines/*.toml.
Each engine lists MIDI notes with a canonical drum slot ("canon") such as snare1.rimshot.
This script picks, for every Metalidim articulation, the library note that best matches it and
writes engine/src/LibraryMaps.generated.cpp. Run:

    python3 tools/gen_library_maps.py /path/to/remidi > engine/src/LibraryMaps.generated.cpp
"""
import pathlib
import sys
import tomllib

ARTS = ["kick", "snare_center", "snare_rimshot", "snare_sidestick", "snare_ghost", "hihat_closed", "hihat_tight",
        "hihat_open", "hihat_pedal", "hihat_pedal_splash", "ride_bow", "ride_bell", "ride_edge", "crash1", "crash2",
        "crash1_choke", "crash2_choke", "china", "splash", "stack", "tom1", "tom2", "tom3", "floor_tom1", "floor_tom2"]

# Engines kept under their original Metalidim ids (saved projects refer to these).
LEGACY_IDS = {"superior_drummer3": "superior3", "ssd5": "ssd5", "rsdrums_monarch": "rsdrums", "general_midi": "gm"}


def open_hat_candidates(level):
    order = [level]
    for d in range(1, 6):
        order += [level + d, level - d]
    out = []
    for l in order:
        if 1 <= l <= 6:
            out += [f"hat.open{l}.edge", f"hat.open{l}", f"hat.open{l}.tip"]
    return out + ["hat.loose.edge", "hat.loose", "hat.loose.tip"]


def cymbal(kind, idx, mute=False):
    if mute:
        return [f"{kind}.{idx}.mute"]
    return [f"{kind}.{idx}.hit", f"{kind}.{idx}.bowtip", f"{kind}.{idx}.bow", f"{kind}.{idx}.edge"]


def candidates(level):
    return {
        "kick": ["kick.main", "kick.alt", "kick.left"],
        "snare_center": ["snare1.hit"],
        "snare_rimshot": ["snare1.rimshot", "snare1.rim"],
        "snare_sidestick": ["snare1.sidestick"],
        "snare_ghost": ["snare1.ghost"],
        "hihat_closed": ["hat.closed.tip", "hat.closed", "hat.closed.edge", "hat.tight.tip", "hat.tight"],
        "hihat_tight": ["hat.tight.tip", "hat.tight", "hat.tight.edge"],
        "hihat_open": open_hat_candidates(level),
        "hihat_pedal": ["hat.pedal"],
        "hihat_pedal_splash": ["hat.pedalsplash"],
        "ride_bow": ["ride.1.bowtip", "ride.1", "ride.1.bow"],
        "ride_bell": ["ride.1.bell", "ride.1.belltip"],
        "ride_edge": ["ride.1.edge"],
        "crash1": cymbal("crash", 1),
        "crash2": cymbal("crash", 2),
        "crash1_choke": cymbal("crash", 1, True),
        "crash2_choke": cymbal("crash", 2, True),
        "china": cymbal("china", 1),
        "splash": cymbal("splash", 1),
        "stack": cymbal("stack", 1),
    }


def pick(notes, cands):
    for c in cands:
        hits = [n for n in notes if n["canon"] == c]
        if hits:
            prim = [n for n in hits if n.get("primary")]
            return (prim or hits)[0]["note"], c
    return -1, ""


def toms(notes):
    """Map the library's toms onto Metalidim's 3 rack + 2 floor toms, high to low."""
    def find(kind, i):
        return pick(notes, [f"tom.{kind}{i}.hit"])
    racks = [find("rack", i) for i in range(1, 9)]
    racks = [r for r in racks if r[0] >= 0]
    floors = [find("floor", i) for i in range(1, 5)]
    floors = [f for f in floors if f[0] >= 0]
    slots = [(-1, "")] * 5
    for i in range(min(3, len(racks))):
        slots[i] = racks[i]
    extra_floors = floors[2:] if len(racks) < 3 else []
    for i in range(min(2, len(floors))):
        slots[3 + i] = floors[i]
    # Fewer than three racks but more than two floors: the highest floor fills the third rack slot.
    if len(racks) < 3 and len(floors) > 2:
        slots[2] = floors[0]
        slots[3] = floors[1]
        slots[4] = floors[2]
    # A fourth rack tom with fewer than two floors becomes a floor slot.
    if len(floors) < 2 and len(racks) > 3:
        free = [3, 4][len(floors):]
        for slot, rack in zip(free, racks[3:]):
            slots[slot] = rack
    del extra_floors
    return slots


def cstr(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def main():
    root = pathlib.Path(sys.argv[1]) / "engines"
    entries = []
    for f in sorted(root.glob("*.toml")):
        d = tomllib.loads(f.read_text(encoding="utf-8"))
        if d["id"] == "midiremap_standard":
            continue  # Drumverter's internal hub layout, not a product
        notes = d["notes"]
        level = d.get("open_hat_level", 2)
        cand = candidates(level)
        result = {}
        for art in ARTS:
            if art.startswith("tom") or art.startswith("floor"):
                continue
            result[art] = pick(notes, cand[art])
        for art, val in zip(["tom1", "tom2", "tom3", "floor_tom1", "floor_tom2"], toms(notes)):
            result[art] = val
        # Crashes: the two lowest-numbered crashes the library has (some layouts start at crash 2).
        crashes = [i for i in range(1, 7) if pick(notes, cymbal("crash", i))[0] >= 0]
        for slot, choke, idx in zip(["crash1", "crash2"], ["crash1_choke", "crash2_choke"], crashes):
            result[slot] = pick(notes, cymbal("crash", idx))
            result[choke] = pick(notes, cymbal("crash", idx, True))
        if len(crashes) == 1:
            result["crash2"], result["crash2_choke"] = (-1, ""), (-1, "")
        core = ["kick", "snare_center", "hihat_closed", "crash1", "tom1", "ride_bow"]
        missing = [c for c in core if result[c][0] < 0]
        if missing:
            print(f"skipped {d['id']}: no {', '.join(missing)}", file=sys.stderr)
            continue  # not a full drum-kit layout (drum machines, minimal pads)
        name = d.get("short_name", d["name"]) if "variant" not in d else d["name"]
        entries.append((LEGACY_IDS.get(d["id"], d["id"]), name, d["vendor"], result, d["id"]))

    print("// GENERATED by tools/gen_library_maps.py — do not edit by hand.")
    print("// Note data: Drumverter engine catalog, https://github.com/nullcrimson/remidi")
    print("// MIT License, Copyright (c) 2026 nullcrimson. See docs/THIRD_PARTY.md.")
    print('#include "LibraryMaps.h"\n')
    print("namespace mdm {\nnamespace detail {\n")
    print("const std::vector<LibraryMapData>& libraryMapData() {")
    print("    static const std::vector<LibraryMapData> maps = {")
    for mid, name, vendor, res, src in entries:
        notes = ", ".join(str(res[a][0]) for a in ARTS)
        labels = ", ".join(cstr(res[a][1]) for a in ARTS)
        print(f"        {{{cstr(mid)}, {cstr(name)}, {cstr(vendor)}, {cstr(src)},\n         {{{notes}}},\n         {{{labels}}}}},")
    print("    };\n    return maps;\n}\n")
    print("}  // namespace detail\n}  // namespace mdm")
    print(f"// {len(entries)} maps", file=sys.stderr)


if __name__ == "__main__":
    main()
