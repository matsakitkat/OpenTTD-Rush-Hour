#!/usr/bin/env python3
"""Generate diagonal (half tile) station sprites. Usage: gen_platforms.py <reference dir> <roof reference dir> <out dir>

Pieces are the half tile tracks upper, lower, left, right. Each piece owns the part of the station between the
perpendicular cuts at the ends of its track, so consecutive pieces of a diagonal line tile the platforms without gaps.
For every piece and side ('outer' towards the tile corner, 'inner' towards the tile middle):
  plat_<piece>_<side>.png        platform strip
  deco_<piece>_<side>.png        station sign and benches standing on the strip
  roof_<piece>_<side>.png        roof structure over that side (pillars at the platform edge), company colour
  glass_<piece>_<side>.png       roof glass (drawn with the transparent palette in game)
  roof_<piece>_island.png / glass_<piece>_island.png  inner roof half for two parallel tracks in one tile:
                                 it ends in a gutter over the middle of the island platform.
World: 16 units per tile, screen sx = 2(y - x), sy = x + y - z, origin = north corner of the tile."""
import json, math, os, sys
import numpy as np
from PIL import Image

REF, REF_ROOF, OUT = sys.argv[1:4]
S2 = math.sqrt(2)
ZTOP = 2.0                 # platform surface
D0, D1 = 3.0, 9.0          # platform: distance from the track centre line (straight platforms are 5 wide; these are 6)
DP = 8.5                   # roof pillars
ISLAND = 8 / S2            # half the distance between the two tracks of one tile
ZP, ZC = 13.0, 21.0        # roof eave and crown height
RIB, PILLAR = 8, 8         # spacing of roof ribs and pillars along the track (in 'a' units, they divide 16)

offs = json.load(open(f"{REF}/offsets.json"))
PAL = Image.open(f"{REF}/0x0430.png").getpalette()

def lum(i):
    r, g, b = PAL[3 * i:3 * i + 3]; return 0.3 * r + 0.59 * g + 0.11 * b

# c = kx x + ky y is the across coordinate, track at c0, 'inner' side at c0 + inner * v * sqrt2;
# a = ax x + ay y runs along the track, the piece owns a in [a0, a0 + 16).
PIECES = {
    "upper": dict(k=(1, 1), c0=8, inner=+1, ak=(1, -1), a0=-8, horizontal=True),
    "lower": dict(k=(1, 1), c0=24, inner=-1, ak=(1, -1), a0=-8, horizontal=True),
    "left":  dict(k=(1, -1), c0=8, inner=-1, ak=(1, 1), a0=8, horizontal=False),
    "right": dict(k=(-1, 1), c0=8, inner=-1, ak=(1, 1), a0=8, horizontal=False),
}

def world(p, a, v):
    P = PIECES[p]
    c = P["c0"] + P["inner"] * v * S2
    (kx, ky), (ax, ay) = P["k"], P["ak"]
    det = kx * ay - ky * ax
    return (c * ay - ky * a) / det, (kx * a - ax * c) / det

def local(p, x, y):
    P = PIECES[p]
    (kx, ky), (ax, ay) = P["k"], P["ak"]
    c = kx * x + ky * y
    return ax * x + ay * y, (c - P["c0"]) / S2 * P["inner"]

def proj(x, y, z):
    return 2 * (y - x), x + y - z

def owns(p, a):
    a0 = PIECES[p]["a0"]; return a0 <= a < a0 + 16

X0, Y0, W, H = -48, -40, 96, 80

class Canvas:
    def __init__(self):
        self.px = np.zeros((H, W), np.uint8); self.depth = np.full((H, W), -1e9)
    def put(self, sx, sy, col, depth):
        c, r = int(math.floor(sx)) - X0, int(math.floor(sy)) - Y0
        if 0 <= r < H and 0 <= c < W and depth >= self.depth[r, c]:
            self.px[r, c] = col; self.depth[r, c] = depth
    def put3(self, x, y, z, col, dx=0):
        sx, sy = proj(x, y, z); self.put(sx + dx, sy, col, x + y + 2 * z)

def save(arr, name):
    ys, xs = np.nonzero(arr)
    if len(xs) == 0: return None
    x0, x1, y0, y1 = xs.min(), xs.max(), ys.min(), ys.max()
    im = Image.fromarray(arr[y0:y1 + 1, x0:x1 + 1], "P"); im.putpalette(PAL)
    im.save(f"{OUT}/{name}.png", transparency=0)
    return {"w": int(x1 - x0 + 1), "h": int(y1 - y0 + 1), "x_offs": int(x0 + X0), "y_offs": int(y0 + Y0)}

STRAIGHT = {"rear": ("0x042e", (0, 0)), "front": ("0x0430", (0, 11))}
DECOR = set(range(34, 38)) | set(range(198, 206)) | {20, 21, 107}

def make_tex(kind):
    name, (bx, by) = STRAIGHT[kind]
    a = np.array(Image.open(f"{REF}/{name}.png")); o = offs[name]
    tex = {}
    sx0 = 2 * (by - bx) + o["x_offs"]; sy0 = bx + by + o["y_offs"]
    for x in range(16):
        for y in range(16):
            sx, sy = proj(x, y, ZTOP)
            px, py = int(math.floor(sx - sx0)), int(math.floor(sy - sy0))
            if 0 <= py < a.shape[0] and 0 <= px < a.shape[1]:
                v = int(a[py, px])
                if v and v not in DECOR and lum(v) > 60: tex[(x, y)] = v
    return tex

TEX = {k: make_tex(k) for k in STRAIGHT}

def tex_lookup(kind, along, across):
    t = TEX[kind]
    x = 2 + int(math.floor(along)) % 12
    y = round(5 - 5 * across) if kind == "rear" else round(11 + 5 * across)
    for dy in (0, -1, 1, -2, 2):
        for dx in (0, 1, -1, 2, -2, 3, -3):
            v = t.get((min(13, max(2, x + dx)), y + dy))
            if v: return v
    return None

FACE_COLS = [4, 2]

def strip_kind(p, side):
    P = PIECES[p]
    vs = D1 if side == "inner" else -D1
    x, y = world(p, 0 + P["a0"] + 8, vs); xt, yt = world(p, P["a0"] + 8, 0)
    above = (x + y) < (xt + yt) if P["horizontal"] else (y - x) < (yt - xt)
    return "rear" if above else "front"

def render_platform(p, side):
    cv = Canvas(); kind = strip_kind(p, side); sgn = 1 if side == "inner" else -1
    low = {}
    for r in range(H):
        for c in range(W):
            sx, sy = c + X0 + 0.5, r + Y0 + 0.5
            s = sy + ZTOP
            x, y = (s - sx / 2) / 2, (s + sx / 2) / 2
            a, v = local(p, x, y)
            if not owns(p, a): continue
            d = v * sgn
            if not (D0 <= d <= D1): continue
            col = tex_lookup(kind, a * 0.75 + 64, (d - D0) / (D1 - D0))
            if col is None: continue
            cv.px[r, c] = col
            low[c] = max(low.get(c, -1), r)
    if PIECES[p]["horizontal"]:
        for c, r in low.items():
            for k in range(int(ZTOP)):
                if r + 1 + k < H and cv.px[r + 1 + k, c] == 0: cv.px[r + 1 + k, c] = FACE_COLS[min(k, 1)]
    return cv.px

def render_end_face(p, side):
    """Front face (curb) at the near end of the strips of the screen-vertical pieces (left, right).
    Their long edges are seen edge on, so the height of the platform only shows at the end facing the viewer.
    The game draws it where the platform run ends."""
    cv = Canvas()
    if PIECES[p]["horizontal"]: return cv.px
    sgn = 1 if side == "inner" else -1
    a_end = PIECES[p]["a0"] + 16
    low = {}
    for r in range(H):
        for c in range(W):
            sx, sy = c + X0 + 0.5, r + Y0 + 0.5
            s = sy + ZTOP
            x, y = (s - sx / 2) / 2, (s + sx / 2) / 2
            a, v = local(p, x, y)
            if not owns(p, a): continue
            if not (D0 <= v * sgn <= D1): continue
            low[c] = max(low.get(c, -1), r)
            low[(c, 'a')] = a
    for c in [k for k in low if not isinstance(k, tuple)]:
        r = low[c]
        # only below the end cut, not below the long sides
        sx, sy = c + X0 + 0.5, r + Y0 + 0.5
        s = sy + ZTOP
        x, y = (s - sx / 2) / 2, (s + sx / 2) / 2
        a, _ = local(p, x, y)
        if a < a_end - 1.5: continue
        for k in range(int(ZTOP)):
            if r + 1 + k < H: cv.px[r + 1 + k, c] = FACE_COLS[min(k, 1)]
    return cv.px

def draw_sign(cv, x, y, facing):
    sx, sy = proj(x, y, ZTOP); sx, sy = int(round(sx)), int(round(sy)); dep = x + y + 50
    if facing:
        for k in range(1, 8):
            cv.put(sx - 3, sy - k, 3, dep); cv.put(sx + 3, sy - k, 2, dep)
        for i in range(-4, 5):
            cv.put(sx + i, sy - 9, 202, dep); cv.put(sx + i, sy - 8, 201, dep); cv.put(sx + i, sy - 7, 200, dep)
        cv.put(sx - 4, sy - 7, 199, dep); cv.put(sx + 4, sy - 9, 203, dep)
    else:
        for k in range(1, 8): cv.put(sx, sy - k, 3, dep)
        for k in range(7, 10): cv.put(sx - 1, sy - k, 201, dep); cv.put(sx, sy - k, 200, dep); cv.put(sx + 1, sy - k, 202, dep)

def draw_bench(cv, x, y, facing):
    sx, sy = proj(x, y, ZTOP); sx, sy = int(round(sx)), int(round(sy)); dep = x + y + 50
    if facing:
        for i in range(-3, 4):
            cv.put(sx + i, sy - 4, 37, dep); cv.put(sx + i, sy - 3, 36, dep); cv.put(sx + i, sy - 2, 34, dep)
        for i in (-3, 3): cv.put(sx + i, sy - 1, 5, dep)
        cv.put(sx - 3, sy - 2, 107, dep)
    else:
        for k, col in ((-3, 37), (-2, 36), (-1, 34)):
            cv.put(sx, sy + k, col, dep); cv.put(sx + 1, sy + k + 1, col, dep)
        cv.put(sx - 1, sy - 2, 107, dep); cv.put(sx, sy, 5, dep); cv.put(sx + 1, sy + 1, 5, dep)
        cv.put(sx, sy - 4, 37, dep)

def render_deco(p, side):
    cv = Canvas(); sgn = 1 if side == "inner" else -1; facing = PIECES[p]["horizontal"]
    a0 = PIECES[p]["a0"]; vm = sgn * (D0 + D1) / 2
    items = [("sign", a0 + 8), ("bench", a0 + 3), ("bench", a0 + 13)] if side == "inner" else [("bench", a0 + 8)]
    for what, a in sorted(items, key=lambda e: sum(world(p, e[1], vm))):
        x, y = world(p, a, vm)
        (draw_sign if what == "sign" else draw_bench)(cv, x, y, facing)
    return cv.px

def arch_z(v):
    return ZP + (ZC - ZP) * max(0.0, 1 - (v / DP) ** 2)

def line3(cv, pts, col, width=1, step=0.04):
    for (x1, y1, z1), (x2, y2, z2) in zip(pts, pts[1:]):
        n = max(1, int(math.dist((x1, y1, z1), (x2, y2, z2)) / step))
        for i in range(n + 1):
            t = i / n
            for w in range(width): cv.put3(x1 + (x2 - x1) * t, y1 + (y2 - y1) * t, z1 + (z2 - z1) * t, col, dx=w)

def render_roof(p, part):
    st, gl = Canvas(), Canvas()
    sgn = 1 if part != "outer" else -1
    vend = ISLAND if part == "island" else DP
    a0 = PIECES[p]["a0"]
    vs = [sgn * vend * i / 60 for i in range(61)]
    for ia in range(0, 16 * 6):
        a = a0 + ia / 6
        for v in vs:
            x, y = world(p, a, v); gl.put3(x, y, arch_z(v), 52)
    for a in range(a0, a0 + 16, RIB):
        pts = [(*world(p, a, v), arch_z(v)) for v in vs]
        line3(st, pts, 202 if (sgn > 0) == (p in ("upper", "right")) else 203, width=2)
    for v, col in ((0, 10), (sgn * vend * 0.5, 9), (sgn * vend, 7)):
        pts = [(*world(p, a0 + t * 0.25, v), arch_z(v)) for t in range(64)] + [(*world(p, a0 + 15.99, v), arch_z(v))]
        line3(st, pts, col)
    for a in range(a0, a0 + 16, PILLAR):
        x, y = world(p, a, sgn * vend); ztop = arch_z(sgn * vend)
        sx, sy = proj(x, y, 0)
        for z in range(int(ZTOP), int(ztop) + 1):
            st.put(sx, sy - z, 8, x + y + 2 * z); st.put(sx + 1, sy - z, 6, x + y + 2 * z)
    return st.px, gl.px

os.makedirs(OUT, exist_ok=True)
meta = {}
for p in PIECES:
    for side in ("outer", "inner"):
        meta[f"plat_{p}_{side}"] = save(render_platform(p, side), f"plat_{p}_{side}")
        meta[f"deco_{p}_{side}"] = save(render_deco(p, side), f"deco_{p}_{side}")
        meta[f"end_{p}_{side}"] = save(render_end_face(p, side), f"end_{p}_{side}")
    for part in ("outer", "inner", "island"):
        s, g = render_roof(p, part)
        meta[f"roof_{p}_{part}"] = save(s, f"roof_{p}_{part}")
        meta[f"glass_{p}_{part}"] = save(g, f"glass_{p}_{part}")
json.dump(meta, open(f"{OUT}/offsets.json", "w"), indent=1)
print(len(meta), "sprites")
