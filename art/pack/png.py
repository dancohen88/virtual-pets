"""Minimal PNG reader (standard library only): 8-bit RGBA or RGB, non-interlaced.

That covers everything Blender writes for us. Returns (width, height, pixels) where pixels is a
bytearray of RGBA bytes, row-major from the TOP row down.
"""
import struct
import zlib

_SIG = b"\x89PNG\r\n\x1a\n"


def read_png(path):
    with open(path, "rb") as f:
        data = f.read()
    if data[:8] != _SIG:
        raise ValueError(f"{path}: not a PNG")
    pos, idat = 8, bytearray()
    width = height = channels = None
    while pos < len(data):
        (n,) = struct.unpack(">I", data[pos:pos + 4])
        kind, body = data[pos + 4:pos + 8], data[pos + 8:pos + 8 + n]
        pos += 12 + n
        if kind == b"IHDR":
            width, height, depth, ctype, _, _, interlace = struct.unpack(">IIBBBBB", body)
            if depth != 8 or ctype not in (2, 6) or interlace:
                raise ValueError(f"{path}: only 8-bit RGB/RGBA non-interlaced PNGs are supported")
            channels = 4 if ctype == 6 else 3
        elif kind == b"IDAT":
            idat += body
        elif kind == b"IEND":
            break
    raw = zlib.decompress(bytes(idat))
    stride = width * channels
    out = bytearray(width * height * 4)
    prev = bytearray(stride)
    i = 0
    for y in range(height):
        filt = raw[i]
        line = bytearray(raw[i + 1:i + 1 + stride])
        i += 1 + stride
        _unfilter(filt, line, prev, channels)
        if channels == 4:
            out[y * width * 4:(y + 1) * width * 4] = line
        else:
            o = y * width * 4
            for x in range(width):
                out[o + x * 4:o + x * 4 + 3] = line[x * 3:x * 3 + 3]
                out[o + x * 4 + 3] = 255
        prev = line
    return width, height, out


def _unfilter(filt, line, prev, bpp):
    """Undo PNG's per-row prediction filter (each byte was stored as a difference from a guess)."""
    n = len(line)
    if filt == 0:
        return
    if filt == 1:  # Sub: guess = the byte one pixel to the left
        for x in range(bpp, n):
            line[x] = (line[x] + line[x - bpp]) & 255
    elif filt == 2:  # Up: guess = the byte above
        for x in range(n):
            line[x] = (line[x] + prev[x]) & 255
    elif filt == 3:  # Average of left and above
        for x in range(n):
            left = line[x - bpp] if x >= bpp else 0
            line[x] = (line[x] + ((left + prev[x]) >> 1)) & 255
    elif filt == 4:  # Paeth: whichever of left / above / upper-left is closest to left+above-upperleft
        for x in range(n):
            a = line[x - bpp] if x >= bpp else 0
            b = prev[x]
            c = prev[x - bpp] if x >= bpp else 0
            p = a + b - c
            pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
            line[x] = (line[x] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
    else:
        raise ValueError(f"bad PNG filter type {filt}")
