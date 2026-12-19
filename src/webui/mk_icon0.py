#!/usr/bin/env python3
"""Make the home-screen tile icon (512x512 RGB PNG) from the author's logo, at every build.

    python3 mk_icon0.py ../images/icon-pm.png icon0.png

Plain Python (zlib only, no PIL): decodes the logo PNG (8-bit gray/RGB/RGBA/palette, non-interlaced), scales it
bilinearly to 512x512 (deterministic: same input, same bytes) and writes an RGB PNG; transparency is put on black.
Replacing images/icon-pm.png updates both the tile and the page favicon.
"""
import struct
import sys
import zlib

SIZE = 512


def read_png(path):
    data = open(path, "rb").read()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise SystemExit("mk_icon0: %s is not a PNG" % path)
    pos, idat, pal, trns = 8, b"", None, None
    while pos < len(data):
        n, typ = struct.unpack(">I4s", data[pos:pos + 8])
        body = data[pos + 8:pos + 8 + n]
        pos += 12 + n
        if typ == b"IHDR":
            w, h, depth, ctype, _, _, inter = struct.unpack(">IIBBBBB", body)
        elif typ == b"PLTE":
            pal = [tuple(body[i:i + 3]) for i in range(0, len(body), 3)]
        elif typ == b"tRNS":
            trns = body
        elif typ == b"IDAT":
            idat += body
        elif typ == b"IEND":
            break
    if depth != 8 or inter or ctype not in (0, 2, 3, 4, 6):
        raise SystemExit("mk_icon0: unsupported PNG (depth %d, type %d, interlace %d)" % (depth, ctype, inter))
    bpp = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[ctype]
    raw = zlib.decompress(idat)
    stride = w * bpp
    rows, prev, p = [], bytearray(stride), 0
    for _ in range(h):
        f = raw[p]
        line = bytearray(raw[p + 1:p + 1 + stride])
        p += 1 + stride
        for i in range(stride):
            a = line[i - bpp] if i >= bpp else 0
            b = prev[i]
            c = prev[i - bpp] if i >= bpp else 0
            if f == 1:
                line[i] = (line[i] + a) & 255
            elif f == 2:
                line[i] = (line[i] + b) & 255
            elif f == 3:
                line[i] = (line[i] + ((a + b) >> 1)) & 255
            elif f == 4:
                pa, pb, pc = abs(b - c), abs(a - c), abs(a + b - 2 * c)
                line[i] = (line[i] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        rows.append(line)
        prev = line
    px = []  # rows of (r, g, b) premultiplied on black
    for line in rows:
        out = []
        for x in range(w):
            q = line[x * bpp:(x + 1) * bpp]
            if ctype == 3:
                r, g, b_ = pal[q[0]]
                al = trns[q[0]] if trns and q[0] < len(trns) else 255
            elif ctype == 2:
                (r, g, b_), al = q, 255
            elif ctype == 6:
                r, g, b_, al = q
            elif ctype == 0:
                r = g = b_ = q[0]; al = 255
            else:
                r = g = b_ = q[0]; al = q[1]
            out.append((r * al / 255.0, g * al / 255.0, b_ * al / 255.0))
        px.append(out)
    return w, h, px


def scale(w, h, px, n=SIZE):
    out = bytearray()
    for y in range(n):
        sy = min(max((y + 0.5) * h / n - 0.5, 0), h - 1)
        y0 = int(sy); y1 = min(y0 + 1, h - 1); fy = sy - y0
        out.append(0)  # filter: none
        for x in range(n):
            sx = min(max((x + 0.5) * w / n - 0.5, 0), w - 1)
            x0 = int(sx); x1 = min(x0 + 1, w - 1); fx = sx - x0
            for k in range(3):
                v = (px[y0][x0][k] * (1 - fx) + px[y0][x1][k] * fx) * (1 - fy) + \
                    (px[y1][x0][k] * (1 - fx) + px[y1][x1][k] * fx) * fy
                out.append(int(v + 0.5))
    return bytes(out)


def write_png(path, raw, n=SIZE):
    def chunk(t, b):
        return struct.pack(">I", len(b)) + t + b + struct.pack(">I", zlib.crc32(t + b) & 0xffffffff)
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", n, n, 8, 2, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


if __name__ == "__main__":
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    write_png(sys.argv[2], scale(*read_png(sys.argv[1])))
