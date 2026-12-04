"""Compare two preview-recorder runs frame by frame (standard library only).

    python3 art/pack/diff_frames.py WHOLE_DIR REGIONS_DIR [--masks OUT_DIR] [--threshold 0]
                                    [--baseline FILE] [--write-baseline FILE]

WHOLE_DIR is a normal `RECORD=<dir>` run, REGIONS_DIR the same tour with `REGIONS=1` (drawn
through dirty regions, as the device does). The tour is deterministic, so the two runs should
match pixel for pixel: any difference is a region bug the device would show.

Prints one line per differing frame (pixel count and bounding box), then a summary. With
--masks, writes each differing frame with its changed pixels painted red, for a quick look.
Exits 1 if any frame differs by more than --threshold pixels, or a frame is missing from
either run.

Frames are matched by beat and frame ("hatch_024.png"), not by the recorder's running index
("0063_"), so adding a beat earlier in the tour doesn't renumber everything after it.

--baseline FILE accepts known differences: a JSON map of frame (beat and frame) to the most
pixels it may differ (art/pack/region_baseline/<pet>.json). Those frames print as KNOWN, a frame that
differs more or isn't listed prints as NEW, and a listed frame that now matches prints as
FIXED (the baseline can shrink). Only NEW and missing frames fail. --write-baseline FILE
saves this run's differences as the new baseline: do that only after looking at them.
"""
import argparse
import json
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from contact_sheet import write_png  # noqa: E402
from png import read_png  # noqa: E402


def rgba_at(px, i, channels):
    return tuple(px[i * channels:i * channels + 3])


def by_frame(directory):
    """{beat_frame.png: file name} for a recorder run, dropping the running index."""
    out = {}
    for n in os.listdir(directory):
        if n.endswith(".png"):
            out[re.sub(r"^\d+_", "", n)] = n
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("whole")
    ap.add_argument("regions")
    ap.add_argument("--masks", help="write red-highlighted copies of differing frames here")
    ap.add_argument("--threshold", type=int, default=0, help="pixels allowed to differ per frame")
    ap.add_argument("--baseline", help="JSON of known differences: {frame: max pixels}")
    ap.add_argument("--write-baseline", help="save this run's differences as a baseline")
    a = ap.parse_args()
    known = {}
    if a.baseline:
        with open(a.baseline) as f:
            known = json.load(f)

    files_w, files_r = by_frame(a.whole), by_frame(a.regions)
    names_w, names_r = set(files_w), set(files_r)
    missing = sorted(names_w ^ names_r)
    for n in missing:
        print(f"MISSING  {n} (only in {'whole' if n in names_w else 'regions'})")
    if a.masks:
        os.makedirs(a.masks, exist_ok=True)

    failed = bool(missing)
    differing = new = 0
    found = {}
    for n in sorted(names_w & names_r):
        w1, h1, p1 = read_png(os.path.join(a.whole, files_w[n]))
        w2, h2, p2 = read_png(os.path.join(a.regions, files_r[n]))
        if (w1, h1) != (w2, h2):
            print(f"SIZE     {n}: {w1}x{h1} vs {w2}x{h2}")
            failed = True
            continue
        c1, c2 = len(p1) // (w1 * h1), len(p2) // (w2 * h2)
        diff = [i for i in range(w1 * h1) if rgba_at(p1, i, c1) != rgba_at(p2, i, c2)]
        if not diff:
            if n in known:
                print(f"FIXED    {n}: was up to {known[n]} px, now matches")
            continue
        differing += 1
        found[n] = len(diff)
        xs, ys = [i % w1 for i in diff], [i // w1 for i in diff]
        if a.baseline:
            label = "KNOWN" if len(diff) <= known.get(n, -1) else "NEW"
        else:
            label = "DIFF" if len(diff) > a.threshold else "within"
        if label in ("NEW", "DIFF"):
            failed = True
            new += label == "NEW"
        print(f"{label:<8} {n}: {len(diff)} px, box x {min(xs)}-{max(xs)} y {min(ys)}-{max(ys)}")
        if a.masks:
            out = bytearray()
            for i in range(w2 * h2):
                out += bytes(rgba_at(p2, i, c2)) + b"\xff"
            for i in diff:
                out[i * 4:i * 4 + 4] = b"\xff\x00\x00\xff"
            write_png(os.path.join(a.masks, files_r[n]), w2, h2, out)

    if a.write_baseline:
        os.makedirs(os.path.dirname(os.path.abspath(a.write_baseline)), exist_ok=True)
        with open(a.write_baseline, "w") as f:
            json.dump(found, f, indent=1, sort_keys=True)
            f.write("\n")
    total = len(names_w & names_r)
    extra = f" ({new} new)" if a.baseline else ""
    print(f"{total} frames compared, {differing} differ{extra}, {len(missing)} missing")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
