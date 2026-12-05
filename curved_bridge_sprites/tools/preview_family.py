#!/usr/bin/env python3
"""Preview a family's corner pieces: one horizontal-diagonal and one vertical-diagonal curved bridge.
Usage: preview_family.py <reference> <draft dir> <family> <out.png> [recolour sprite id]"""
import json, os, sys
from PIL import Image, ImageDraw
REF, DRAFT, FAMILY, OUT = sys.argv[1:5]
fams = json.load(open(os.path.join(os.path.dirname(__file__), "families.json")))
fam = fams[FAMILY]
pal = sys.argv[5] if len(sys.argv) > 5 else fam["pal"]
ro = json.load(open(f"{REF}/offsets.json")); do = json.load(open(f"{DRAFT}/offsets.json"))
rc = json.load(open(f"{REF}/recolour.json")) if pal else None
D = {"NE": (-1, 0), "SE": (0, 1), "SW": (1, 0), "NW": (0, -1)}
REV = {"NE": "SW", "SW": "NE", "SE": "NW", "NW": "SE"}
def step_dir(a, b): return [k for k, v in D.items() if v == (b[0] - a[0], b[1] - a[1])][0]
def piece(d_in, d_out):
    if d_in == d_out: return "x" if d_in in ("NE", "SW") else "y"
    return {frozenset({"NE", "NW"}): "upper", frozenset({"SE", "SW"}): "lower",
            frozenset({"NW", "SW"}): "left", frozenset({"NE", "SE"}): "right"}[frozenset({REV[d_in], d_out})]
def load(path):
    im = Image.open(path)
    if rc:
        m = rc[pal]; p = im.getpalette(); im = Image.eval(im, lambda v: m[v]); im.putpalette(p)
    return im.convert("RGBA")
def render(route):
    pieces = []
    for i, t in enumerate(route):
        d_in = step_dir(route[i - 1], t) if i > 0 else step_dir(t, route[i + 1])
        d_out = step_dir(t, route[i + 1]) if i + 1 < len(route) else d_in
        pieces.append((t, piece(d_in, d_out)))
    canvas = Image.new("RGBA", (420, 300), (0, 0, 0, 0)); OX, OY = 210, 40
    origin = lambda t: (OX + 32 * (t[1] - t[0]), OY + 16 * (t[0] + t[1]))
    g = ImageDraw.Draw(canvas)
    for tx in range(-2, 9):
        for ty in range(-2, 9):
            x, y = origin((tx, ty)); y += 40
            g.polygon([(x, y), (x + 32, y + 16), (x, y + 32), (x - 32, y + 16)], fill=(96, 150, 72, 255), outline=(80, 132, 60, 255))
    for t, p in sorted(pieces, key=lambda tp: (tp[0][0] + tp[0][1], tp[0][1] - tp[0][0])):
        x, y = origin(t)
        if p in ("x", "y"):
            back, front = fam[p]
            fdx = 24 if p == "x" else -24
            for name, dx, dy in ((back, 0, 0), (front, fdx, 12)):
                o = ro[name]; canvas.alpha_composite(load(f"{REF}/{name}.png"), (x + o["x_offs"] + dx, y + o["y_offs"] + dy))
        else:
            for layer in ("back", "front"):
                k = f"{p}_{layer}"
                if k in do: o = do[k]; canvas.alpha_composite(load(f"{DRAFT}/{k}.png"), (x + o["x_offs"], y + o["y_offs"]))
    bg = Image.new("RGBA", canvas.size, (210, 225, 240, 255)); bg.alpha_composite(canvas)
    return bg
h = render([(0, 6), (1, 6), (2, 6), (3, 6), (3, 5), (4, 5), (4, 4), (5, 4), (5, 3), (5, 2), (5, 1)]).crop((60, 120, 410, 230))
v = render([(-1, 1), (0, 1), (1, 1), (2, 1), (2, 2), (3, 2), (3, 3), (4, 3), (4, 4), (4, 5), (4, 6)]).crop((120, 30, 300, 290))
out = Image.new("RGB", (h.width + v.width + 10, max(h.height, v.height) + 18), (255, 255, 255))
out.paste(h, (0, 18)); out.paste(v, (h.width + 10, 18))
ImageDraw.Draw(out).text((4, 3), FAMILY + (f"  (recolour {pal})" if pal else ""), fill=(0, 0, 0))
out = out.resize((out.width * 3, out.height * 3), Image.NEAREST)
out.save(OUT)
