"""Build each pet's asset pack: Blender renders -> one binary file the firmware reads.

Run from the repo root (standard library only, no installs):
    python3 art/pack/build_pack.py                  # every pet in packs.json
    python3 art/pack/build_pack.py husky            # one pet
    python3 art/pack/build_pack.py husky --group egg=path/to/egg_husky_frames.json   # override a group

Inputs: packs.json maps pet -> {group: frames-JSON, or {"json": ..., "skip": [frames]}, or a list of
those gathered into one group (e.g. the baby's idle and eat loops)}; the
special group "sounds" points at sounds/device/sounds.json (made by sounds/export_device.py). Each
frames JSON (written by the Blender scripts) lists PNG frames and an anchor pixel (the point the
game positions the sprite by, e.g. where the egg touches the floor). A home JSON (art/homes/)
has an "egg_ground" anchor instead: its frames (day, night, window-frame and nest-rim overlays,
and awake_day/awake_night: the room without the bed, shown while the pet is awake) become
"home/<frame>" (or one "home/bg" for a single background), and its "glass" rect becomes
"home/glass", a sprite with no pixels whose rectangle the game clips window weather to. When a home has
both rooms, the bed itself is cut out as "home/bed_day" / "home/bed_night": the pixels where the
room with the bed differs from the one without (bed, cushion and its shadow), so the game can slide
the bed in and out instead of swapping rooms. A frames JSON may
also list "points" ({"mouth": [x, y], ...}, pixels like the anchor): each becomes "<group>/@<name>", a 1x1
sprite with no pixels whose offset from the anchor is the point (e.g. "baby/@mouth" for catching treats). Sprites are named "<group>/<frame>", e.g. "egg/stage0", so game code never
mentions which pet it is.

Output: art/packs/<pet>.pack (gitignored: a build output). Format, all little-endian:

    header   "PETP"  u16 version=1  u16 count  u32 reserved=0              (12 bytes)
    index    count x { char name[24] (NUL-padded)  u16 w  u16 h
                       i16 ox  i16 oy  u32 offset  u32 length }             (40 bytes each)
    data     one run-length-encoded sprite per entry

(ox, oy) is the sprite's top-left corner relative to its anchor. An entry with h = 0 is a
SOUND instead ("snd/<name>"): w = sample rate, data = 16-bit signed mono PCM (2-byte aligned). Pixels are RGB565, the
display's own 16-bit format. Each row is a sequence of ops; an op byte is (type << 6) | (n - 1):
    0 SKIP n      transparent pixels
    1 RUN n       one colour (u16) repeated n times
    2 LITERAL n   n colours (u16 each) follow
    3 END         rest of the row is transparent (n unused)
Alpha is cut at 50%: the ink outlines hide the hard edge, so no blending is needed.
"""
import argparse
import json
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)
from png import read_png  # noqa: E402

VERSION = 1
NAME_LEN = 24
TRANSPARENT = 0xF81F  # magenta: the colour key. Real pixels of this exact colour are nudged.
SKIP, RUN, LITERAL, END = 0, 1, 2, 3
MAX_N = 64
ALPHA_CUT = 128


def rgb565(r, g, b):
    c = ((r * 31 + 127) // 255) << 11 | ((g * 63 + 127) // 255) << 5 | ((b * 31 + 127) // 255)
    return c ^ 0x0020 if c == TRANSPARENT else c  # flip a green bit: invisible, keeps the key free


def to_pixels(w, h, rgba):
    """RGBA bytes -> list of rows of RGB565 values or None (transparent)."""
    rows = []
    for y in range(h):
        row = []
        o = y * w * 4
        for x in range(w):
            i = o + x * 4
            row.append(rgb565(rgba[i], rgba[i + 1], rgba[i + 2]) if rgba[i + 3] >= ALPHA_CUT else None)
        rows.append(row)
    return rows


def crop(rows):
    """Bounding box of the opaque pixels: (left, top, right, bottom), exclusive right/bottom."""
    ys = [y for y, r in enumerate(rows) if any(p is not None for p in r)]
    if not ys:
        return 0, 0, 1, 1
    xs = [x for r in rows for x, p in enumerate(r) if p is not None]
    return min(xs), ys[0], max(xs) + 1, ys[-1] + 1


def op(kind, n):
    return bytes([(kind << 6) | (n - 1)])


def encode_row(row):
    out = bytearray()
    x, w = 0, len(row)
    literal = []

    def flush():
        while literal:
            chunk = literal[:MAX_N]
            del literal[:MAX_N]
            out.extend(op(LITERAL, len(chunk)))
            for c in chunk:
                out.extend(struct.pack("<H", c))

    while x < w:
        if row[x] is None:
            flush()
            end = x
            while end < w and row[end] is None:
                end += 1
            if end == w:
                out.extend(op(END, 1))
                return bytes(out)
            n = end - x
            while n > 0:
                k = min(n, MAX_N)
                out.extend(op(SKIP, k))
                n -= k
            x = end
            continue
        c = row[x]
        end = x
        while end < w and row[end] == c:
            end += 1
        n = end - x
        if n >= 3:  # a run of 3+ beats storing the colours literally
            flush()
            while n > 0:
                k = min(n, MAX_N)
                out.extend(op(RUN, k))
                out.extend(struct.pack("<H", c))
                n -= k
        else:
            literal.extend(row[x:end])
        x = end
    flush()
    return bytes(out)


def decode(data, w, h):
    """Python mirror of the firmware decoder, used to verify every sprite round-trips."""
    rows, i = [], 0
    for _ in range(h):
        row = []
        while len(row) < w:
            b = data[i]
            i += 1
            kind, n = b >> 6, (b & 63) + 1
            if kind == SKIP:
                row.extend([None] * n)
            elif kind == RUN:
                (c,) = struct.unpack_from("<H", data, i)
                i += 2
                row.extend([c] * n)
            elif kind == LITERAL:
                row.extend(struct.unpack_from(f"<{n}H", data, i))
                i += 2 * n
            else:
                row.extend([None] * (w - len(row)))
        if len(row) != w:
            raise ValueError("row overran its width")
        rows.append(row)
    return rows


def load_group(group, frames_json, skip=()):
    with open(frames_json) as f:
        spec = json.load(f)
    base = os.path.dirname(frames_json)
    glass = None
    if "egg_ground" in spec:  # a home, anchored where the egg sits
        glass = spec.get("glass")
        spec = {"anchor": spec["egg_ground"], "frames": spec.get("frames", {"bg": spec["name"] + ".png"})}
    ax, ay = spec["anchor"]
    ax, ay = round(ax), round(ay)
    sprites = []
    if glass:  # a rectangle stored as a sprite with no pixels (every row is just END)
        gx, gy, gw, gh = (round(v) for v in glass)
        sprites.append(dict(name=f"{group}/glass", w=gw, h=gh, ox=gx - ax, oy=gy - ay,
                            rows=[[None] * gw for _ in range(gh)]))
    # Named points (e.g. the baby's mouth, where a treat is caught), in the frames' pixels like the
    # anchor: each becomes "<group>/@<point>", a 1x1 sprite with no pixels whose offset is the point.
    for point, (px, py) in spec.get("points", {}).items():
        sprites.append(dict(name=f"{group}/@{point}", w=1, h=1, ox=round(px) - ax, oy=round(py) - ay,
                            rows=[[None]]))
    for frame, rel in spec["frames"].items():
        if frame in skip:
            continue
        w, h, rgba = read_png(os.path.join(base, rel))
        rows = to_pixels(w, h, rgba)
        l, t, r, b = crop(rows)
        if frame in ("day", "night", "bg", "awake_day", "awake_night"):  # full-screen backgrounds keep their full frame
            l, t, r, b = 0, 0, w, h
        cropped = [row[l:r] for row in rows[t:b]]
        name = f"{group}/{frame}"
        if len(name) >= NAME_LEN:
            raise ValueError(f"sprite name too long (max {NAME_LEN - 1}): {name}")
        sprites.append(dict(name=name, w=r - l, h=b - t, ox=l - ax, oy=t - ay, rows=cropped))
    for light in ("day", "night"):
        if light in spec["frames"] and f"awake_{light}" in spec["frames"]:
            sprites.append(bed_sprite(group, light, base, spec["frames"], ax, ay))
    return sprites


BED_DIFF = 2  # per channel, out of 255: below this the two renders agree (render noise)


def bed_sprite(group, light, base, frames, ax, ay):
    """The bed alone: the room-with-bed's pixels wherever it differs from the room without."""
    w, h, with_bed = read_png(os.path.join(base, frames[light]))
    w2, h2, without = read_png(os.path.join(base, frames[f"awake_{light}"]))
    if (w, h) != (w2, h2):
        raise ValueError(f"{group}: {light} and awake_{light} differ in size")
    full = to_pixels(w, h, with_bed)
    rows = []
    for y in range(h):
        row = []
        for x in range(w):
            i = (y * w + x) * 4
            differs = max(abs(with_bed[i + k] - without[i + k]) for k in range(3)) > BED_DIFF
            row.append(full[y][x] if differs else None)
        rows.append(row)
    l, t, r, b = crop(rows)
    return dict(name=f"{group}/bed_{light}", w=r - l, h=b - t, ox=l - ax, oy=t - ay,
                rows=[row[l:r] for row in rows[t:b]])


def load_sounds(sounds_json):
    if not os.path.exists(sounds_json):
        # Generated, so missing on a fresh clone. The device falls back to simple tones.
        print(f"  (no sounds: {sounds_json} missing; run python3 sounds/export_device.py)")
        return []
    with open(sounds_json) as f:
        spec = json.load(f)
    base = os.path.dirname(sounds_json)
    out = []
    for name, info in spec.items():
        with open(os.path.join(base, info["file"]), "rb") as f:
            pcm = f.read()
        out.append(dict(name=f"snd/{name}", w=info["rate"], h=0, ox=0, oy=0, pcm=pcm))
    return out


def write_pack(path, sprites):
    sprites = sorted(sprites, key=lambda s: s["name"])
    blobs = [s["pcm"] if "pcm" in s else b"".join(encode_row(r) for r in s["rows"]) for s in sprites]
    offset = 12 + 40 * len(sprites)
    index = bytearray()
    pads = []
    for s, blob in zip(sprites, blobs):
        pad = offset % 2  # PCM is read as 16-bit samples: keep every blob 2-byte aligned
        offset += pad
        pads.append(pad)
        if "pcm" not in s and decode(blob, s["w"], s["h"]) != s["rows"]:
            raise AssertionError(f"{s['name']}: RLE round-trip mismatch")
        index += struct.pack("<24sHHhhII", s["name"].encode(), s["w"], s["h"], s["ox"], s["oy"],
                             offset, len(blob))
        offset += len(blob)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(b"PETP" + struct.pack("<HHI", VERSION, len(sprites), 0))
        f.write(index)
        for pad, blob in zip(pads, blobs):
            f.write(b"\0" * pad + blob)
    return blobs


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("pets", nargs="*", help="pets to build (default: all in packs.json)")
    ap.add_argument("--group", action="append", default=[], metavar="GROUP=FRAMES_JSON",
                    help="use this frames JSON for a group instead of the manifest's")
    args = ap.parse_args()

    with open(os.path.join(HERE, "packs.json")) as f:
        manifest = json.load(f)
    overrides = dict(g.split("=", 1) for g in args.group)
    for pet in args.pets or list(manifest):
        groups = dict(manifest[pet])
        groups.update(overrides)
        sprites = []
        for group, entries in groups.items():
            # A group may gather several frames JSONs (e.g. the baby's idle and eat loops): a list.
            for entry in entries if isinstance(entries, list) else [entries]:
                rel, skip = (entry, ()) if isinstance(entry, str) else (entry["json"], entry.get("skip", ()))
                path = rel if os.path.isabs(rel) else os.path.join(ROOT, rel)
                if not os.path.exists(path):
                    print(f"  ! {pet}: missing {rel} (run its Blender script first); skipping it in '{group}'")
                    continue
                sprites += load_sounds(path) if group == "sounds" else load_group(group, path, skip)
        out = os.path.join(ROOT, "art", "packs", f"{pet}.pack")
        blobs = write_pack(out, sprites)
        raw = sum(s["w"] * s["h"] * 2 for s in sprites if "pcm" not in s)
        packed = os.path.getsize(out)
        img_bytes = sum(len(b) for s, b in zip(sorted(sprites, key=lambda s: s["name"]), blobs) if "pcm" not in s)
        print(f"{pet}: {len(sprites)} entries, {packed / 1024:.1f} KB "
              f"(images: raw RGB565 {raw / 1024:.1f} KB, {raw / max(1, img_bytes):.1f}x smaller; "
              f"sounds {(sum(map(len, blobs)) - img_bytes) / 1024:.1f} KB) -> {os.path.relpath(out, ROOT)}")
        for s, blob in zip(sorted(sprites, key=lambda s: s["name"]), blobs):
            if "pcm" in s:
                print(f"    {s['name']:<22} {len(blob) // 2 * 1000 // s['w']:>5} ms sound           {len(blob) / 1024:5.1f} KB")
                continue
            print(f"    {s['name']:<22} {s['w']:>3}x{s['h']:<3} anchor offset ({s['ox']:>4},{s['oy']:>4})  "
                  f"{len(blob) / 1024:5.1f} KB")


if __name__ == "__main__":
    main()
