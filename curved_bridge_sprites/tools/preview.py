#!/usr/bin/env python3
"""Assemble a preview of a curved bridge (straight X -> diagonal -> straight Y) from straight and corner sprites."""
import json, sys
import numpy as np
from PIL import Image, ImageDraw

REF, DRAFT, OUT = sys.argv[1], sys.argv[2], sys.argv[3]
SCALE = int(sys.argv[4]) if len(sys.argv) > 4 else 4
ro = json.load(open(f"{REF}/offsets.json")); do = json.load(open(f"{DRAFT}/offsets.json"))

D = {"NE": (-1, 0), "SE": (0, 1), "SW": (1, 0), "NW": (0, -1)}
REV = {"NE": "SW", "SW": "NE", "SE": "NW", "NW": "SE"}
def step_dir(a, b):
    d = (b[0] - a[0], b[1] - a[1])
    return [k for k, v in D.items() if v == d][0]
def piece(d_in, d_out):
    if d_in == d_out: return "x" if d_in in ("NE", "SW") else "y"
    e = {REV[d_in], d_out}
    return {frozenset({"NE", "NW"}): "upper", frozenset({"SE", "SW"}): "lower",
            frozenset({"NW", "SW"}): "left", frozenset({"NE", "SE"}): "right"}[frozenset(e)]

# route: straight X heading SW, diagonal run, straight Y heading NW
route = [(0, 6), (1, 6), (2, 6), (3, 6), (3, 5), (4, 5), (4, 4), (5, 4), (5, 3), (5, 2), (5, 1)]
if len(sys.argv) > 5: route = json.loads(sys.argv[5])
pieces = []
for i, t in enumerate(route):
    d_in = step_dir(route[i - 1], t) if i > 0 else step_dir(t, route[i + 1])
    d_out = step_dir(t, route[i + 1]) if i + 1 < len(route) else d_in
    pieces.append((t, piece(d_in, d_out)))

def load(path):
    img = Image.open(path).convert("RGBA"); return img
canvas = Image.new("RGBA", (520, 360), (0, 0, 0, 0))
OX, OY = 260, 60
def origin(t): return OX + 32 * (t[1] - t[0]), OY + 16 * (t[0] + t[1])
g = ImageDraw.Draw(canvas)
for tx in range(-1, 9):
    for ty in range(-1, 9):
        x, y = origin((tx, ty)); y += 40  # ground lies a bit lower than the bridge deck
        g.polygon([(x, y), (x + 32, y + 16), (x, y + 32), (x - 32, y + 16)], fill=(96, 150, 72, 255), outline=(80, 132, 60, 255))

def blit(img, x, y): canvas.alpha_composite(img, (x, y))
for t, p in sorted(pieces, key=lambda tp: (tp[0][0] + tp[0][1], tp[0][1] - tp[0][0])):
    x, y = origin(t)
    if p == "x":
        for name, dx, dy in (("0x09f9", 0, 0), ("0x09fd", 24, 12)):
            o = ro[name]; blit(load(f"{REF}/{name}.png"), x + o["x_offs"] + dx, y + o["y_offs"] + dy)
    elif p == "y":
        for name, dx, dy in (("0x09fa", 0, 0), ("0x09fe", -24, 12)):
            o = ro[name]; blit(load(f"{REF}/{name}.png"), x + o["x_offs"] + dx, y + o["y_offs"] + dy)
    else:
        for layer in ("back", "front"):
            k = f"{p}_{layer}"
            if k in do: o = do[k]; blit(load(f"{DRAFT}/{k}.png"), x + o["x_offs"], y + o["y_offs"])
bg = Image.new("RGBA", canvas.size, (210, 225, 240, 255)); bg.alpha_composite(canvas)
bg = bg.resize((bg.width * SCALE // 2, bg.height * SCALE // 2), Image.NEAREST)
bg.convert("RGB").save(OUT)
print([p for _, p in pieces])
