#!/usr/bin/env python3
"""Pack the generated corner pieces into a base GRF (container version 1) for the game.
Usage: make_grf.py <families dir> <out.grf>
Sprite order: family (girder, wood, concrete, archgirder, cantilever, tubular) x piece (upper, lower, left, right) x layer (back, front).
This order must match SPR_CURVED_BRIDGE_BASE usage in tunnelbridge_cmd.cpp."""
import json, struct, sys
from PIL import Image

FAMILIES = ["girder", "wood", "concrete", "archgirder", "cantilever", "tubular"]
PIECES = ["upper", "lower", "left", "right"]
LAYERS = ["back", "front"]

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
    out = bytearray()
    count = 0
    for fam in FAMILIES:
        offs = json.load(open(f"{src}/{fam}/offsets.json"))
        for piece in PIECES:
            for layer in LAYERS:
                key = f"{piece}_{layer}"
                img = Image.open(f"{src}/{fam}/{key}.png")
                assert img.mode == "P", (fam, key, img.mode)
                if img.width == 0 or img.height == 0:
                    img = Image.new("P", (1, 1), 0)
                out += sprite(img, offs[key]["x_offs"], offs[key]["y_offs"])
                count += 1
    out += b"\x00\x00"
    open(dst, "wb").write(out)
    print(f"{count} sprites, {len(out)} bytes -> {dst}")

if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
