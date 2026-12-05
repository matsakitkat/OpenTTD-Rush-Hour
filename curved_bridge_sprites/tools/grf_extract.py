#!/usr/bin/env python3
"""Extract sprites from an OpenTTD base graphics GRF (container version 2) to PNG.

Usage: grf_extract.py <file.grf> <palettes.h> <out_dir> <sprite id> [<sprite id> ...]
Sprite ids are base sprite numbers as used in OpenTTD's source (e.g. 0x9F9), i.e. the
index of the entry in the GRF data section. Writes <id>.png (8bpp palette image, index 0
transparent) and offsets.json with the x/y offsets of each sprite.
Port of spriteloader/grf.cpp (DecodeSingleSprite / LoadSpriteV2).
"""
import json, re, struct, sys
from PIL import Image

SIG = b"\x00\x00GRF\x82\x0d\x0a\x1a\x0a"

def read_palette(path):
    src = open(path, encoding="utf-8").read()
    body = src[src.index("_palette = {"):]
    cols = [(0, 0, 0)] + [tuple(map(int, m)) for m in re.findall(r"M\(\s*(\d+),\s*(\d+),\s*(\d+)\)", body)[:255]]
    flat = []
    for c in cols: flat += list(c)
    return flat

def decompress(buf, pos, num):
    out = bytearray()
    while len(out) < num:
        code = buf[pos]; pos += 1
        if code < 0x80:
            size = 0x80 if code == 0 else code
            out += buf[pos:pos + size]; pos += size
        else:
            code -= 256
            off = ((code & 7) << 8) | buf[pos]; pos += 1
            size = -(code >> 3)
            for _ in range(size):
                out.append(out[-off])
    if len(out) != num:
        raise ValueError("corrupt sprite")
    return bytes(out), pos

def decode(buf, pos, num_total):
    start = pos
    sprite_type = buf[pos]; zoom = buf[pos + 1]; pos += 2
    h, w, xo, yo = struct.unpack_from("<HHhh", buf, pos); pos += 8
    colour = sprite_type & 0x07
    chunked = sprite_type & 0x08
    bpp = (3 if colour & 1 else 0) + (1 if colour & 2 else 0) + (1 if colour & 4 else 0)
    if chunked:
        decomp = struct.unpack_from("<I", buf, pos)[0]; pos += 4
    else:
        decomp = w * h * bpp
    data, pos = decompress(buf, pos, decomp)
    pix = bytearray(w * h)  # palette index, 0 = transparent
    if chunked:
        long_off = decomp > 0xFFFF
        wide = w > 256
        for y in range(h):
            off = struct.unpack_from("<I" if long_off else "<H", data, y * (4 if long_off else 2))[0]
            p = off
            while True:
                if wide:
                    v = struct.unpack_from("<HH", data, p); p += 4
                    last = v[0] & 0x8000; length = v[0] & 0x7FFF; skip = v[1]
                else:
                    last = data[p] & 0x80; length = data[p] & 0x7F; skip = data[p + 1]; p += 2
                for x in range(length):
                    px = data[p + x * bpp: p + (x + 1) * bpp]
                    pix[y * w + skip + x] = px[-1] if colour & 4 else 1
                p += length * bpp
                if last: break
    else:
        for i in range(w * h):
            px = data[i * bpp:(i + 1) * bpp]
            pix[i] = px[-1] if colour & 4 else 1
    return dict(w=w, h=h, x_offs=xo, y_offs=yo, zoom=zoom, colour=colour, pix=bytes(pix))

def load(path):
    buf = open(path, "rb").read()
    assert buf[:10] == SIG, "not a container v2 GRF"
    data_offset = struct.unpack_from("<I", buf, 10)[0]
    old_pos = 14
    # sprite section: id -> list of (pos, length)
    sect = {}
    p = old_pos + data_offset
    while True:
        sid = struct.unpack_from("<I", buf, p)[0]; p += 4
        if sid == 0: break
        ln = struct.unpack_from("<I", buf, p)[0]; p += 4
        sect.setdefault(sid, []).append((p, ln))
        p += ln
    # data section
    entries = []
    p = old_pos + 1  # skip compression byte
    while True:
        num = struct.unpack_from("<I", buf, p)[0]; p += 4
        if num == 0: break
        t = buf[p]; p += 1
        if t == 0xFD:
            entries.append(("ref", struct.unpack_from("<I", buf, p)[0]))
        else:
            entries.append(("pseudo", bytes(buf[p:p + num])))
        p += num
    return buf, sect, entries

def get_sprite(buf, sect, entries, index, zoom=0):
    kind, sid = entries[index]
    if kind != "ref": return None
    for pos, ln in sect.get(sid, []):
        if buf[pos + 1] == zoom and (buf[pos] & 0x04) and not (buf[pos] & 0x01):
            return decode(buf, pos, ln)
    return None

def main():
    grf, pal_h, out = sys.argv[1:4]
    ids = [int(x, 0) for x in sys.argv[4:] if not x.startswith("pal:")]
    pals = [int(x[4:], 0) for x in sys.argv[4:] if x.startswith("pal:")]
    pal = read_palette(pal_h)
    buf, sect, entries = load(grf)
    offs = {}
    for i in ids:
        s = get_sprite(buf, sect, entries, i)
        if s is None:
            print(f"{i:#x}: not found"); continue
        img = Image.frombytes("P", (s["w"], s["h"]), s["pix"])
        img.putpalette(pal)
        img.info["transparency"] = 0
        img.save(f"{out}/{i:#06x}.png", transparency=0)
        offs[f"{i:#06x}"] = dict(w=s["w"], h=s["h"], x_offs=s["x_offs"], y_offs=s["y_offs"])
        print(f"{i:#x}: {s['w']}x{s['h']} offs ({s['x_offs']},{s['y_offs']})")
    json.dump(offs, open(f"{out}/offsets.json", "w"), indent=1)
    # recolour sprites: 256 entry index maps (first byte of the pseudo sprite is unused)
    recol = {}
    for i in pals:
        kind, data = entries[i]
        assert kind == "pseudo" and len(data) >= 257, f"{i:#x} is not a recolour sprite"
        recol[f"{i:#06x}"] = list(data[1:257])
        print(f"{i:#x}: recolour table")
    if recol: json.dump(recol, open(f"{out}/recolour.json", "w"))

if __name__ == "__main__":
    main()
