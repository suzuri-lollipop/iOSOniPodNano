#!/usr/bin/env python3
"""
Converts a normal PNG into Apple's "CgBI" iPhone PNG (what Xcode's pngcrush -iphone does):
BGRA byte order, premultiplied alpha, raw deflate stream without zlib header, CgBI chunk
before IHDR. This is the format of the stock iOS 4 app icons.

Usage: png_to_cgbi.py <input.png> <output.png> [size]
Needs only the Python standard library (decodes 8-bit RGB/RGBA non-interlaced PNGs).
"""
import struct, sys, zlib

def read_png(path):
    data = open(path, "rb").read()
    assert data[:8] == b"\x89PNG\r\n\x1a\n", "not a PNG"
    pos, idat, ihdr = 8, b"", None
    while pos < len(data):
        ln, typ = struct.unpack(">I4s", data[pos:pos+8])
        body = data[pos+8:pos+8+ln]
        if typ == b"IHDR": ihdr = body
        elif typ == b"IDAT": idat += body
        pos += 12 + ln
    w, h, depth, ctype, _, _, interlace = struct.unpack(">IIBBBBB", ihdr)
    assert depth == 8 and ctype in (2, 6) and interlace == 0, "need 8-bit RGB/RGBA, non-interlaced"
    bpp = 4 if ctype == 6 else 3
    raw = zlib.decompress(idat)
    stride = w * bpp
    rows, prev = [], bytearray(stride)
    i = 0
    for _ in range(h):
        f = raw[i]; line = bytearray(raw[i+1:i+1+stride]); i += 1 + stride
        for x in range(stride):
            a = line[x-bpp] if x >= bpp else 0
            b = prev[x]
            c = prev[x-bpp] if x >= bpp else 0
            if f == 1: line[x] = (line[x] + a) & 255
            elif f == 2: line[x] = (line[x] + b) & 255
            elif f == 3: line[x] = (line[x] + (a + b) // 2) & 255
            elif f == 4:
                p = a + b - c; pa, pb, pc = abs(p-a), abs(p-b), abs(p-c)
                pr = a if pa <= pb and pa <= pc else (b if pb <= pc else c)
                line[x] = (line[x] + pr) & 255
        rows.append(bytes(line)); prev = line
    px = []
    for r in rows:
        for x in range(w):
            p = r[x*bpp:(x+1)*bpp]
            px.append((p[0], p[1], p[2], p[3] if bpp == 4 else 255))
    return w, h, px

def resize(w, h, px, size):
    # simple box filter (area average) -- enough for downscaling an icon
    out = []
    for oy in range(size):
        y0, y1 = oy * h / size, (oy + 1) * h / size
        for ox in range(size):
            x0, x1 = ox * w / size, (ox + 1) * w / size
            acc = [0.0] * 4; tot = 0.0
            for y in range(int(y0), min(h, int(y1) + 1)):
                wy = min(y + 1, y1) - max(y, y0)
                if wy <= 0: continue
                for x in range(int(x0), min(w, int(x1) + 1)):
                    wx = min(x + 1, x1) - max(x, x0)
                    if wx <= 0: continue
                    k = wx * wy; p = px[y * w + x]
                    for c in range(4): acc[c] += p[c] * k
                    tot += k
            out.append(tuple(int(round(v / tot)) for v in acc))
    return size, size, out

def chunk(typ, body):
    return struct.pack(">I", len(body)) + typ + body + struct.pack(">I", zlib.crc32(typ + body) & 0xffffffff)

def write_cgbi(path, w, h, px):
    raw = bytearray()
    for y in range(h):
        raw.append(0)
        for x in range(w):
            r, g, b, a = px[y * w + x]
            raw += bytes(((b * a + 127) // 255, (g * a + 127) // 255, (r * a + 127) // 255, a))
    co = zlib.compressobj(9, zlib.DEFLATED, -15)
    idat = co.compress(bytes(raw)) + co.flush()
    png = b"\x89PNG\r\n\x1a\n"
    png += chunk(b"CgBI", bytes((0x50, 0x00, 0x20, 0x02)))
    png += chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0))
    png += chunk(b"IDAT", idat)
    png += chunk(b"IEND", b"")
    open(path, "wb").write(png)

if __name__ == "__main__":
    src, dst = sys.argv[1], sys.argv[2]
    w, h, px = read_png(src)
    if len(sys.argv) > 3 and int(sys.argv[3]) != w:
        w, h, px = resize(w, h, px, int(sys.argv[3]))
    write_cgbi(dst, w, h, px)
    print(f"  [cgbi] {src} -> {dst} ({w}x{h})")
