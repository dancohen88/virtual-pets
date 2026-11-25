"""Tile PNG frames into one contact sheet (standard library only).

    python3 art/pack/contact_sheet.py OUT.png FRAME.png [FRAME.png ...] [--cols 4] [--scale 1]

Used to review the simulator's recorded frames (RECORD=<dir>) at a glance.
"""
import argparse
import os
import struct
import sys
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from png import read_png  # noqa: E402


def write_png(path, w, h, rgba):
    raw = b"".join(b"\x00" + bytes(rgba[y * w * 4:(y + 1) * w * 4]) for y in range(h))

    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))

    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(raw, 6)) + chunk(b"IEND", b""))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("out")
    ap.add_argument("frames", nargs="+")
    ap.add_argument("--cols", type=int, default=4)
    ap.add_argument("--scale", type=int, default=1, help="nearest-neighbour blow-up")
    ap.add_argument("--gap", type=int, default=4)
    a = ap.parse_args()
    imgs = [read_png(p) for p in a.frames]
    fw, fh = imgs[0][0] * a.scale, imgs[0][1] * a.scale
    rows = (len(imgs) + a.cols - 1) // a.cols
    W, H = a.cols * fw + (a.cols + 1) * a.gap, rows * fh + (rows + 1) * a.gap
    sheet = bytearray(b"\x30\x30\x30\xff" * (W * H))
    for i, (w, h, px) in enumerate(imgs):
        ox = a.gap + (i % a.cols) * (fw + a.gap)
        oy = a.gap + (i // a.cols) * (fh + a.gap)
        for y in range(h * a.scale):
            src = px[(y // a.scale) * w * 4:(y // a.scale + 1) * w * 4]
            if a.scale > 1:
                src = b"".join(bytes(src[x * 4:x * 4 + 4]) * a.scale for x in range(w))
            o = ((oy + y) * W + ox) * 4
            sheet[o:o + len(src)] = src
    write_png(a.out, W, H, sheet)
    print(f"{a.out}: {len(imgs)} frames, {W}x{H}")


if __name__ == "__main__":
    main()
