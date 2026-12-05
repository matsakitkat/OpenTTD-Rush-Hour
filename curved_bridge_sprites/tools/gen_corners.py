#!/usr/bin/env python3
"""Generate draft 45-degree corner pieces for a straight OpenTTD bridge, procedurally.

Geometry (tile local units, 16 per tile, screen: sx = 2(y-x), sy = x+y-z):
  straight X deck covers y in [A, 16-A]; corner pieces are bands of the same width (in x+y or x-y space),
  e.g. UPPER = band A <= x+y <= 16-A, which joins seamlessly to straight decks and to other corners.
Draft = deck texture resampled from the straight deck along the diagonal + trusses copied from the straight
front truss, sheared so they lie along the diagonal. Output: <name>_back.png / <name>_front.png + offsets.json,
in the same sprite frame (origin = tile north corner) as the straight bridge sprites.
"""
import json, math, sys
import numpy as np
from PIL import Image

REF = sys.argv[1] if len(sys.argv) > 1 else "reference"
OUT = sys.argv[2] if len(sys.argv) > 2 else "draft"
FAMILY = sys.argv[3] if len(sys.argv) > 3 else "girder"
FAM = json.load(open(__import__("os").path.join(__import__("os").path.dirname(__file__), "families.json")))[FAMILY]
FLOOR_X, FRONT_X = FAM["x"]
FLOOR_Y = FAM["y"][0]
FENCE_MODE = FAM["fence"]
A = 4  # deck inset from the tile edge, units (fitted below for other families)

offs = json.load(open(f"{REF}/offsets.json"))
pal_img = Image.open(f"{REF}/{FLOOR_X}.png")
PAL = pal_img.getpalette()

def sprite(name, dx=0, dy=0):
    a = np.array(Image.open(f"{REF}/{name}.png"))
    o = offs[name]
    return a, o["x_offs"] + dx, o["y_offs"] + dy

floor, fx0, fy0 = sprite(FLOOR_X)
front, tx0, ty0 = sprite(FRONT_X, 24, 12)  # the front truss is drawn at (x, y + 12): +24, +12 on screen

def px(arr, x0, y0, sx, sy):
    c, r = sx - x0, sy - y0
    if 0 <= r < arr.shape[0] and 0 <= c < arr.shape[1]: return int(arr[r, c])
    return 0

def plane(sx, sy, z):
    """Screen pixel centre -> deck plane coordinates (x, y)."""
    u, v = sx + 0.5, sy + 0.5 + z
    return (v - u / 2) / 2, (v + u / 2) / 2

# --- deck height: fit the straight deck parallelogram to the opaque pixels of the floor sprite ---
def fit_z(insets):
    best = None
    h, w = floor.shape
    for a in insets:
        for z in range(-10, 30):
            score = 0
            for r in range(h):
                for c in range(w):
                    x, y = plane(c + fx0, r + fy0, z)
                    inside = 0 <= x <= 16 and a <= y <= 16 - a
                    op = floor[r, c] != 0
                    score += (1 if op else -2) if inside else 0
            if best is None or score > best[0]: best = (score, z, a)
    return best[1], best[2]
Z, A = fit_z([4] if FENCE_MODE == "girder" else range(2, 7))

# deck thickness: opaque pixels below the front edge (y = 16-A) of the straight deck, middle column
def thickness():
    c = floor.shape[1] // 2
    sx = c + fx0
    # front edge at y = 16-A: sy = x + y - Z with sx = 2(y-x) -> x = y - sx/2
    y = 16 - A; x = y - sx / 2
    sy_edge = int(math.floor(x + y - Z))
    t = 0
    while px(floor, fx0, fy0, sx, sy_edge + 1 + t): t += 1
    return max(1, t), px(floor, fx0, fy0, sx, sy_edge + 1)
TH, FACE = thickness()

FRONT_RAISE = int(__import__("os").environ.get("FRONT_RAISE", "-4"))  # px: lift of the front truss of UPPER/LOWER pieces (negative = lower)

RAIL_LIT = 7   # rail top colour in the straight deck
RAIL_COLOURS = {5, 6, 7}

def floor_sample(xs, ys):
    """Deck texture at plane point, with the straight rails removed (replaced by ballast from beside them)."""
    for dy in (0, 1.5, -1.5, 2.5, -2.5):
        sx, sy = int(math.floor(2 * (ys + dy - xs))), int(math.floor(xs + ys + dy - Z))
        v = px(floor, fx0, fy0, sx, sy)
        if v not in RAIL_COLOURS: return v
    return v

def rail_positions(arr, x0, y0, colour, axis):
    """Across positions (units) of the rails of a straight deck: X deck -> y, Y deck -> x."""
    ks = []
    for r in range(arr.shape[0]):
        for c in range(arr.shape[1]):
            if arr[r, c] == colour:
                sx, sy = c + x0 + 0.5, r + y0 + 0.5
                # only pixels on the deck itself (not arches, cables, railings above it)
                px_, py_ = plane(c + x0, r + y0, Z)
                across = py_ if axis == "X" else px_
                if not (A - 0.5 <= across <= 16 - A + 0.5): continue
                ks.append(sy + sx / 2 if axis == "X" else sy - sx / 2)
    if not ks: return []
    ks.sort()
    groups = [[ks[0]]]
    for k in ks[1:]:
        if k - groups[-1][-1] > 1.5: groups.append([k])
        else: groups[-1].append(k)
    groups = [g for g in groups if len(g) >= 4]
    return sorted(((sum(g) / len(g)) + Z) / 2 for g in groups)

floor_y, fyx0, fyy0 = sprite(FLOOR_Y)
def detect_rails(arr, x0, y0, axis):
    """Find the rail colour (a light grey forming exactly two lines) and the rail positions."""
    best = None
    for v in sorted(set(arr[arr > 0].tolist())):
        r, g, b = PAL[3 * v:3 * v + 3]
        if max(r, g, b) - min(r, g, b) > 12 or (r + g + b) / 3 < 90: continue
        try:
            pos = rail_positions(arr, x0, y0, v, axis)
        except IndexError:
            continue
        if len(pos) == 2 and (best is None or (r + g + b) > best[0]): best = (r + g + b, v, pos)
    return (best[1], best[2]) if best else (None, None)

RAIL_LIT, RAILS_X = detect_rails(floor, fx0, fy0, "X")         # y of the rails on NE/SW edges
RAIL_LIT_Y, RAILS_Y = detect_rails(floor_y, fyx0, fyy0, "Y")   # x of the rails on NW/SE edges
if RAILS_Y is None:  # not found on the Y deck: mirror the X deck
    RAIL_LIT_Y, RAILS_Y = RAIL_LIT, sorted(16 - y for y in RAILS_X)
RAIL_COLOURS = {5, 6, 7, RAIL_LIT, RAIL_LIT_Y}

# --- truss pattern: shear the straight front truss so the X-direction becomes horizontal ---
def truss_pattern():
    rows = {}
    h, w = front.shape
    for r in range(h):
        for c in range(w):
            v = front[r, c]
            if not v: continue
            sx, sy = c + tx0, r + ty0
            rows[(sx % 32, sy + (sx >> 1))] = v
    rmax = max(k[1] for k in rows)
    return {(k[0], k[1] - rmax): v for k, v in rows.items()}  # rows relative to the bottom chord (0 = bottom)
TRUSS = truss_pattern()
TRUSS_H = -min(k[1] for k in TRUSS)

FRONT_EXTRA = int(__import__("os").environ.get("FRONT_EXTRA", "0"))  # px: lowering of sheared front fences

def shear_pattern(pixels, edge_inv):
    """Flatten a fence drawn along an X-axis line: rows r = sy + (sx + p) // 2, columns wrapped to the 32 px
    tile period. The pixel-pair parity p is chosen so that the fence's bottom edge is as flat as possible.
    Rows are returned relative to the deck edge row of the straight bridge (edge_inv)."""
    best = None
    for p in (0, 1):
        bottom = {}
        for sx, sy, v in pixels:
            r = sy + ((sx + p) >> 1)
            bottom[sx] = max(bottom.get(sx, r), r)
        cols = sorted(bottom)
        rough = sum(abs(bottom[a] - bottom[b]) for a, b in zip(cols, cols[1:]) if b == a + 1)
        if best is None or rough < best[0]: best = (rough, p)
    p = best[1]
    pat = {}
    for sx, sy, v in pixels:
        pat[(sx % 32, sy + ((sx + p) >> 1) - edge_inv)] = v
    return pat

def collect(arr, x0, y0, select=lambda sx, sy: True):
    out = []
    for r in range(arr.shape[0]):
        for c in range(arr.shape[1]):
            v = int(arr[r, c])
            if v and select(c + x0, r + y0): out.append((c + x0, r + y0, v))
    return out

if FENCE_MODE == "shear":
    FRONT_PAT = shear_pattern(collect(front, tx0, ty0), 2 * (16 - A) - Z)
    def _is_back_fence(sx, sy):
        x, y = plane(sx, sy, Z)
        return y < A - 0.25
    BACK_PAT = shear_pattern(collect(floor, fx0, fy0, _is_back_fence), 2 * A - Z)

def edge_on_bar(pat):
    """Representative columns (a post) of a flattened fence, for drawing it edge-on: {row: (col0, col1)}."""
    counts = {}
    for (c, r), v in pat.items(): counts[c] = counts.get(c, 0) + 1
    if not counts: return {}
    c0 = max(counts, key=lambda c: (counts[c], -c))
    c1 = (c0 + 1) % 32
    rows = sorted({r for (c, r) in pat if c in (c0, c1)})
    return {r: (pat.get((c0, r), 0), pat.get((c1, r), 0)) for r in rows}

# Procedural horizontal truss in the style of the straight girder truss.
# k = rows above the deck line (0 = bottom). Panels are 16 px wide, posts at sx = 8 (mod 16) so that a post
# always stands where a diagonal truss meets a straight one at a tile corner.
CHORD_TOP = [75, 73, 72]          # top chord, from the top row down
CHORD_BOTTOM = [73, 72, 71]       # bottom chord, from the top row down
POST = {-1: 72, 0: 73, 1: 75}     # post columns, left to right
BRACE, BRACE_SHADE = 5, 3
def truss_h_pixel(sx, k):
    top = TRUSS_H - 1 - k          # row from the top of the truss
    if top < 3: return CHORD_TOP[top]
    if k < 3: return CHORD_BOTTOM[2 - k]
    d = (sx - 8) % 16
    if d in (15, 0, 1): return POST[{15: -1, 0: 0, 1: 1}[d]]
    # X brace inside the panel: cols 2..14, rows 3..TRUSS_H-4
    span_w, span_h = 12, TRUSS_H - 7
    u = d - 2; vrow = top - 3
    a = round(u * span_h / span_w); b = round((span_w - u) * span_h / span_w)
    if vrow == a or vrow == b: return BRACE
    if vrow == a + 1 or vrow == b + 1: return BRACE_SHADE
    return 0

# Pieces: (name, along-line coordinate fn, across fn (0..1 across the band), band test, truss lines)
#   line = (layer, kind, c, sx range) where kind 'h' = horizontal line x+y=c, 'v' = vertical line x-y=c
PIECES = {
    "upper": dict(band=lambda x, y: A <= x + y <= 16 - A, across=lambda x, y: x + y, along=lambda x, y: x - y,
                  lines=[("back", "h", A), ("front", "h", 16 - A)]),
    "lower": dict(band=lambda x, y: 16 + A <= x + y <= 32 - A, across=lambda x, y: x + y - 16, along=lambda x, y: x - y,
                  lines=[("back", "h", 16 + A), ("front", "h", 32 - A)]),
    "left":  dict(band=lambda x, y: A <= x - y <= 16 - A, across=lambda x, y: x - y, along=lambda x, y: x + y,
                  lines=[("back", "v", 16 - A), ("front", "v", A)]),
    "right": dict(band=lambda x, y: A <= y - x <= 16 - A, across=lambda x, y: y - x, along=lambda x, y: x + y,
                  lines=[("back", "v", -(16 - A)), ("front", "v", -A)]),
}

def in_tile(x, y): return 0 <= x < 16 and 0 <= y < 16

# The two edges each corner piece joins, as (kind, fixed coordinate): 'X' edges are x = const (NE/SW, joined by
# straight X decks), 'Y' edges are y = const (NW/SE, joined by straight Y decks). Rails are paired so that the
# rail lines run along the band.
EDGES = {"upper": (("X", 0), ("Y", 0), False), "lower": (("X", 16), ("Y", 16), False),
         "left": (("X", 16), ("Y", 0), True), "right": (("X", 0), ("Y", 16), True)}

# Rails on corner pieces use one profile for every edge, so that a diagonal run has perfectly straight rails.
# The profile is the average of the straight X rails and the (mirrored) straight Y rails, which splits the
# small difference between them evenly over the joints with straight decks (well under 1 px each).
RAILS_DIAG = [(a + b) / 2 for a, b in zip(RAILS_X, RAILS_Y)]

def rail_segments(piece):
    (k1, c1), (k2, c2), descending = EDGES[piece]
    a = [(c1, y) for y in RAILS_DIAG]
    if descending:
        b = [(16 - y, c2) for y in RAILS_DIAG]   # x - y or y - x is constant along the band
    else:
        b = [(y, c2) for y in RAILS_DIAG]        # x + y is constant along the band
    return list(zip(a, b))

def draw_rails(arr, piece):
    vertical = piece in ("left", "right")
    for (x1, y1), (x2, y2) in rail_segments(piece):
        n = 200
        for i in range(n + 1):
            t = i / n
            x, y = x1 + (x2 - x1) * t, y1 + (y2 - y1) * t
            sx, sy = int(math.floor(2 * (y - x))), int(math.floor(x + y - Z))
            c, r = sx - X0, sy - Y0
            if not (0 <= r < H and 0 <= c < W): continue
            arr[r, c] = RAIL_LIT_Y if vertical else RAIL_LIT
            if vertical:
                if c + 1 < W and arr[r, c + 1] not in (RAIL_LIT_Y, RAIL_LIT): arr[r, c + 1] = 5
            else:
                if r + 1 < H and arr[r + 1, c] != RAIL_LIT: arr[r + 1, c] = 5

X0, Y0, W, H = -40, -60, 80, 100   # canvas in tile frame

def render(piece):
    p = PIECES[piece]
    back = np.zeros((H, W), np.uint8); fr = np.zeros((H, W), np.uint8)
    # deck top surface
    for r in range(H):
        for c in range(W):
            x, y = plane(c + X0, r + Y0, Z)
            if in_tile(x, y) and p["band"](x, y):
                xs = p["along"](x, y) % 16
                ys = p["across"](x, y)
                back[r, c] = floor_sample(xs, ys) or FACE
    draw_rails(back, piece)
    # deck front face (thickness) under the lower screen edge of the band
    for c in range(W):
        col = back[:, c]
        nz = np.nonzero(col)[0]
        if len(nz):
            bot = nz.max()
            for t in range(1, TH + 1):
                if bot + t < H and not back[bot + t, c]: back[bot + t, c] = FACE
    # trusses
    for layer, kind, cval in p["lines"]:
        tgt = back if layer == "back" else fr
        for c in range(W):
            sx = c + X0
            if kind == "h":
                # points on x + y = cval: sx = 2(y - x) -> x = (cval - sx/2) / 2
                x = (cval - (sx + 0.5) / 2) / 2; y = cval - x
                if not in_tile(x, y): continue
                base = int(math.floor(cval - Z))  # deck top surface row on this line
                if FENCE_MODE == "shear":
                    pat = FRONT_PAT if layer == "front" else BACK_PAT
                    extra = FRONT_EXTRA if layer == "front" else 0
                    for (pc, pr), v in pat.items():
                        if pc == sx % 32:
                            rr = base + pr + extra - Y0
                            if 0 <= rr < H: tgt[rr, c] = v
                    continue
                if layer == "front": base -= FRONT_RAISE
                for k in range(TRUSS_H):
                    v = truss_h_pixel(sx, k)
                    rr = base - k - Y0
                    if v and 0 <= rr < H: tgt[rr, c] = v
            else:
                # vertical screen line x - y = cval: sx = -2 cval; seen edge-on -> a post-coloured bar
                if FENCE_MODE == "shear":
                    if sx != -2 * cval: continue
                    bar = edge_on_bar(FRONT_PAT)  # both sides use the outer (front) face, so they match
                    # every point of the line carries the fence above it; nearer points (lower on screen) win
                    pts = []
                    for r in range(H):
                        x, y = plane(sx, r + Y0, Z)
                        if in_tile(x, x - cval): pts.append(r)
                    for r in pts:
                        for pr, (v0, v1) in bar.items():
                            rr = r + pr
                            if 0 <= rr < H:
                                if v0: tgt[rr, c] = v0
                                if v1 and c + 1 < W: tgt[rr, c + 1] = v1
                    continue
                if sx != -2 * cval and sx != -2 * cval - 1: continue
                for r in range(H):
                    x, y = plane(sx, r + Y0, Z)
                    yy = x - cval  # point on the line at this row
                    if not in_tile(x, x - cval): continue
                    top = r - TRUSS_H
                    v = TRUSS.get((0, 0)) or FACE
                    for rr in range(max(0, top), r + 1): tgt[rr, c] = v if rr in (top, r) else (v if sx % 2 else FACE)
    if FENCE_MODE == "shear" and FAM.get("overhead") and piece in ("left", "right"):
        draw_overhead(fr, piece)
    return back, fr

def draw_overhead(arr, piece):
    """Overhead bracing of enclosed bridges, seen from the side on screen-vertical diagonal pieces:
    cross beams (cantilever) or half rings (tubular) between the tops of the two edge-on side walls."""
    bar = edge_on_bar(FRONT_PAT)
    if not bar: return
    top_rel = min(bar)                              # top of the side walls, relative to the deck line
    colours = [v for v in (bar[top_rel][0], bar[top_rel][1]) if v] or [FACE]
    main, shade = colours[0], colours[-1]
    lines = [cv for _, kind, cv in PIECES[piece]["lines"]]
    sx_a, sx_b = sorted(-2 * cv for cv in lines)    # the two side walls
    # rows of this piece's deck line (same for both walls): sample the line through the middle of the band
    mid = (lines[0] + lines[1]) / 2
    rows = [r for r in range(H) if in_tile(*plane(int(-2 * mid), r + Y0, Z)) and
            in_tile(plane(int(-2 * mid), r + Y0, Z)[0], plane(int(-2 * mid), r + Y0, Z)[0] - mid)]
    if not rows: return
    for r in rows[::8]:                             # one member per 8 px of the line (half a tile)
        rr = r + top_rel
        if FAM["overhead"] == "beams":
            for c in range(sx_a + 1, sx_b + 1):
                cc = c - X0
                if 0 <= rr < H and 0 <= cc < W: arr[rr, cc] = main
                if 0 <= rr + 1 < H and 0 <= cc < W: arr[rr + 1, cc] = shade
        else:
            cx, rad = (sx_a + sx_b + 1) / 2, (sx_b - sx_a + 1) / 2
            for k in range(0, 181, 3):
                a = math.radians(k)
                c = int(round(cx + rad * math.cos(a))) - X0
                y = int(round(rr - rad * 0.6 * math.sin(a)))
                if 0 <= y < H and 0 <= c < W: arr[y, c] = main

def save(arr, name):
    nz = np.argwhere(arr)
    (r0, c0), (r1, c1) = nz.min(0), nz.max(0) + 1
    img = Image.fromarray(arr[r0:r1, c0:c1], "P"); img.putpalette(PAL)
    img.save(f"{OUT}/{name}.png", transparency=0)
    return dict(w=int(c1 - c0), h=int(r1 - r0), x_offs=int(c0 + X0), y_offs=int(r0 + Y0))

if __name__ == "__main__":
    import os; os.makedirs(OUT, exist_ok=True)
    meta = dict(family=FAMILY, deck_z=Z, deck_thickness=TH, inset=A, truss_height=TRUSS_H, front_raise=FRONT_RAISE,
                rails_x=RAILS_X, rails_y=RAILS_Y, rails_diag=RAILS_DIAG)
    for piece in PIECES:
        b, f = render(piece)
        meta[f"{piece}_back"] = save(b, f"{piece}_back")
        if f.any(): meta[f"{piece}_front"] = save(f, f"{piece}_front")
    json.dump(meta, open(f"{OUT}/offsets.json", "w"), indent=1)
    print(json.dumps(meta))
