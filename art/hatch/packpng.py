"""Reads sprites out of an asset pack (format in art/pack/build_pack.py) as RGBA PNG bytes, for
mockups that need a sprite on its own (the pet without the room). Standard library only."""
import struct
import zlib

KEY = 0xF81F  # the colour key (magenta): transparent


def sprites(path):
    """{name: (w, h, ox, oy, rgba bytes)} for every sprite in the pack."""
    d = open(path, "rb").read()
    n = struct.unpack_from("<H", d, 6)[0]
    out = {}
    for i in range(n):
        name, w, h, ox, oy, off, _ = struct.unpack_from("<24sHHhhII", d, 12 + 40 * i)
        name = name.rstrip(b"\0").decode()
        px, p = [], off
        for _ in range(h):
            row = []
            while len(row) < w:
                op = d[p]; p += 1
                t, k = op >> 6, (op & 63) + 1
                if t == 0:
                    row += [KEY] * k
                elif t == 1:
                    row += [struct.unpack_from("<H", d, p)[0]] * k; p += 2
                elif t == 2:
                    row += list(struct.unpack_from("<%dH" % k, d, p)); p += 2 * k
                else:
                    break
            px += (row + [KEY] * w)[:w]
        rgba = bytearray()
        for c in px:
            if c == KEY:
                rgba += b"\0\0\0\0"
            else:
                rgba += bytes((((c >> 11) & 31) * 255 // 31, ((c >> 5) & 63) * 255 // 63, (c & 31) * 255 // 31, 255))
        out[name] = (w, h, ox, oy, bytes(rgba))
    return out


def png(w, h, rgba):
    def chunk(t, b):
        return struct.pack(">I", len(b)) + t + b + struct.pack(">I", zlib.crc32(t + b) & 0xFFFFFFFF)
    raw = b"".join(b"\0" + rgba[y * w * 4:(y + 1) * w * 4] for y in range(h))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))
