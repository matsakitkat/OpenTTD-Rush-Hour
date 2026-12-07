#!/usr/bin/env python3
"""Pack the diagonal station sprites into a base GRF (container version 1) for the game.
Usage: make_grf.py <sprites dir> <out.grf>
Sprite order: piece (upper, lower, left, right) x kind (see KINDS).
This order must match DiagonalStationSprite in diagonal_station_base.h."""
import json, struct, sys
from PIL import Image

PIECES = ["upper", "lower", "left", "right"]
KINDS = ["plat_{p}_outer", "plat_{p}_inner", "deco_{p}_outer", "deco_{p}_inner",
         "roof_{p}_outer", "roof_{p}_inner", "roof_{p}_island",
         "glass_{p}_outer", "glass_{p}_inner", "glass_{p}_island",
         "end_{p}_outer", "end_{p}_inner"]

def sprite(img, x_offs, y_offs):
    w, h = img.size
    data = bytes(img.getdata())
    assert len(data) == w * h and h <= 255 and 8 + w * h <= 0xFFFF
    out = bytearray(struct.pack("<HBBHhh", 8 + w * h, 0x01, h, w, x_offs, y_offs))
    for i in range(0, len(data), 127):
        chunk = data[i:i + 127]
        out.append(len(chunk))
        out += chunk
    return bytes(out)

def main(src, dst):
    offs = json.load(open(f"{src}/offsets.json"))
    out = bytearray()
    count = 0
    for p in PIECES:
        for kind in KINDS:
            key = kind.format(p=p)
            o = offs.get(key)
            if o is None:
                img, o = Image.new("P", (1, 1), 0), {"x_offs": 0, "y_offs": 0}
            else:
                img = Image.open(f"{src}/{key}.png")
            assert img.mode == "P", (key, img.mode)
            out += sprite(img, o["x_offs"], o["y_offs"])
            count += 1
    out += b"\x00\x00"
    open(dst, "wb").write(out)
    print(f"{count} sprites, {len(out)} bytes -> {dst}")

if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
