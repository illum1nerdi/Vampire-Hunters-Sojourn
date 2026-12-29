"""Drawing tools: pictures of NES color numbers, a broad pen for the logo, and the MMC5's color limits."""
import re, pathlib
import numpy as np
from PIL import Image, ImageDraw
here = pathlib.Path(__file__).parent
RGB = np.array([(c >> 16, c >> 8 & 255, c & 255) for c in (int(x, 16) for x in re.findall(r"0x([0-9A-F]{6})", (here / "../../src/platform/colors.c").read_text()))], np.uint8)
W, H, K, NONE = 256, 240, 0x0F, 255
Q = 4
yy, xx = np.mgrid[0:H, 0:W] + 0.5

def blank(c=K): return np.full((H, W), c, np.uint8)
def poly(*pts):
    im = Image.new("L", (W * Q, H * Q)); ImageDraw.Draw(im).polygon([(x * Q, y * Q) for x, y in pts], fill=1)
    return np.asarray(im, float).reshape(H, Q, W, Q).mean((1, 3)) > .5
def rect(x0, y0, x1, y1):
    m = np.zeros((H, W), bool); m[max(0, y0):max(0, y1), max(0, x0):max(0, x1)] = True; return m
def disc(x, y, r, ry=None): return ((xx - x) / r) ** 2 + ((yy - y) / (ry or r)) ** 2 < 1
def limb(pts, w0, w1):
    """A stroke that gets thinner: branches, arms."""
    m = np.zeros((H, W), bool); n = len(pts) - 1
    for i in range(n):
        (x0, y0), (x1, y1) = pts[i], pts[i + 1]
        dx, dy = x1 - x0, y1 - y0; L = dx * dx + dy * dy or 1
        t = np.clip(((xx - x0) * dx + (yy - y0) * dy) / L, 0, 1)
        w = w0 + (w1 - w0) * (i + t) / n
        m |= np.hypot(xx - x0 - t * dx, yy - y0 - t * dy) < w / 2 + .15
    return m
def shift(m, dx, dy, fill=False):
    o = np.full_like(m, fill); h, w = m.shape
    o[max(0, dy):h + min(0, dy), max(0, dx):w + min(0, dx)] = m[max(0, -dy):h + min(0, -dy), max(0, -dx):w + min(0, -dx)]
    return o
def rim(m, dx, dy): return m & ~shift(m, dx, dy)  # the edge on the side the light comes from: (1,0) = left edge
def grow(m, diag=True):
    o = m.copy()
    for dx in (-1, 0, 1):
        for dy in (-1, 0, 1):
            if (dx or dy) and (diag or not (dx and dy)): o |= shift(m, dx, dy)
    return o
def noise(seed, px, py, w=128, h=H, oct=3):
    """Smooth, and repeats every w dots across."""
    r = np.random.default_rng(seed); out = np.zeros((h, w)); amp = 1; tot = 0
    for o in range(oct):
        cx, cy = max(1, px * 2 ** o), max(2, py * 2 ** o); g = r.random((cy + 1, cx))
        X = np.arange(w) / w * cx; Y = np.arange(h) / h * cy; ix, iy = X.astype(int), Y.astype(int); fx, fy = X - ix, Y - iy
        fx, fy = fx * fx * (3 - 2 * fx), (fy * fy * (3 - 2 * fy))[:, None]
        a, b = g[iy][:, ix % cx], g[iy][:, (ix + 1) % cx]; c, d = g[iy + 1][:, ix % cx], g[iy + 1][:, (ix + 1) % cx]
        out += amp * ((a * (1 - fx) + b * fx) * (1 - fy) + (c * (1 - fx) + d * fx) * fy); tot += amp; amp /= 2
    return out / tot

# ---- the logo's letters: strokes of a broad pen, from the baseline up ----
X = 17
def bez(*p):
    p = np.array(p, float); t = np.linspace(0, 1, 60)[:, None]
    if len(p) == 2: return p[0] + (p[1] - p[0]) * t
    if len(p) == 3: return (1-t)**2*p[0] + 2*t*(1-t)*p[1] + t*t*p[2]
    return (1-t)**3*p[0] + 3*t*(1-t)**2*p[1] + 3*t*t*(1-t)*p[2] + t**3*p[3]
G = {
 "u": (16, [((1,X-1),(3,X)), ((3,X),(3,3)), ((3,3),(4,-.5),(8,0),(11,4)), ((11,X),(11,2)), ((11,2),(12,0),(14,1.5))]),
 "r": (13, [((1,X-2),(3,X)), ((3,X),(3,0)), ((3,0),(5,0)), ((3,11),(6,X+1),(9,X),(11,X-2))]),
 "e": (14, [((2.5,8.5),(11,11)), ((11,11),(11,X+1),(6,X+1),(3.5,14)), ((3.5,14),(1,10),(1.5,0),(7,0)), ((7,0),(10,0),(11.5,3))]),
 "o": (15, [((7,X),(1,X-1),(1,1),(7,0)), ((7,0),(13,1),(13,X-1),(7,X))]),
 "s": (13, [((10.5,14),(8,X+1.5),(2,X),(2.5,12.5)), ((2.5,12.5),(3,9),(11,9),(10.5,4)), ((10.5,4),(10,-1),(3,-.5),(1.5,3))]),
 "i": (8, [((1.5,X-1),(3.5,X)), ((3.5,X),(3.5,2)), ((3.5,2),(4.5,0),(6.5,1.5)), ((3,23.5),(4.5,22.5))]),
 "n": (16, [((1,X-2),(3,X)), ((3,X),(3,0)), ((3,12),(7,X+2),(11,X+1),(11,11)), ((11,11),(11,2)), ((11,2),(12,0),(14,1.5))]),
 "a": (15, [((3,14),(6,X+1),(11,X+1),(11,11)), ((11,11),(11,2)), ((11,2),(12,0),(14,1.5)), ((11,9),(3,9),(1,4),(3,1)), ((3,1),(6,-1.5),(9,1),(11,4))]),
 "t": (12, [((5,24),(5,4)), ((5,4),(5.5,-1),(8.5,-.5),(10.5,2.5)), ((1.5,X-1),(9.5,X-.2))]),
 "m": (24, [((1,X-2),(3,X)), ((3,X),(3,0)), ((3,12),(6,X+2),(11,X+1),(11,11)), ((11,11),(11,0)), ((11,12),(14,X+2),(19,X+1),(19,11)), ((19,11),(19,2)), ((19,2),(20,0),(22,1.5))]),
 "p": (15, [((1,X-1),(3,X)), ((3,X),(3,-8)), ((1,-8),(6,-7.4)), ((3,12),(7,X+2),(13,X),(12.5,8)), ((12.5,8),(12,-1),(6,-1),(3,3))]),
 "j": (10, [((2,X-1),(5,X)), ((5,X),(5,0)), ((5,0),(5,-7),(1,-8.5),(-3,-5)), ((4.5,23.5),(6,22.5))]),
 "'": (6, [((3,27),(3.6,24),(1.5,21))]),
 "V": (25, [((0,26.5),(6,28.3)), ((5,28),(6,16),(12.5,1)), ((12.5,1),(18.5,13),(20.5,28)), ((18,27),(26,28.3))]),
 "H": (26, [((1,27),(8,28.3)), ((5,28),(4.6,14),(5,1)), ((1.5,.8),(9,1)), ((18,27),(25,28.3)), ((20,28),(19.6,14),(20,1)), ((17,.8),(25,1)), ((5,13.5),(12,17.5),(20,14.5))]),
 "S": (25, [((20.5,21),(19,30.5),(4,31),(4,21.5)), ((4,21.5),(4,13.5),(20.5,16.5),(20.5,8)), ((20.5,8),(20.5,-2.5),(5,-2),(2.5,7)), ((20.5,27.5),(20.5,20)), ((2.5,8.5),(2.5,1))]),
}
def write(text, x, base, size=1., long=2.45, thin=1.05, ang=-38, wide=1.12, gap=0):
    """Returns the ink, the capitals' ink and where it ends."""
    q = 6; ink = np.zeros((H * q, W * q), bool); caps = ink.copy()
    c, d = np.cos(np.radians(ang)), np.sin(np.radians(ang)); Y, Xs = (np.mgrid[0:H * q, 0:W * q] + .5) / q
    for ch in text:
        if ch == " ": x += 8 * size; continue
        w, strokes = G[ch]
        for s in strokes:
            for px, py in bez(*s) * [size * wide, -size] + [x + 1.2 * size, base]:
                r = 3.4 * size + 1; x0, x1, y0, y1 = [max(0, int(v * q)) for v in (px - r, px + r, py - r, py + r)]
                u = Xs[y0:y1, x0:x1] - px; v = Y[y0:y1, x0:x1] - py
                hit = (np.abs(u * c + v * d) < long * size) & (np.abs(-u * d + v * c) < thin * size)
                ink[y0:y1, x0:x1] |= hit
                if ch.isupper(): caps[y0:y1, x0:x1] |= hit
        x += w * size * wide + gap
    f = lambda m, t: m.reshape(H, q, W, q).mean((1, 3)) > t
    m = f(ink, .47)
    return m, f(caps, .25) & m, x

# ---- the MMC5's limits: each 8x8 tile has one of four palettes of three colors, over one shared black ----
LUM = RGB @ np.array([.3, .59, .11])
def dist(c, d): return float((((RGB[c & 63].astype(float) - RGB[d & 63]) * [.55, .77, .33]) ** 2).sum())
def fit(a, bands):
    """bands: (first line, last line, palettes). Every tile takes the palette that costs least. Returns the picture and how many dots changed."""
    o = a.copy(); changed = []
    for y0, y1, pals in bands:
        assert y0 % 8 == 0 and len(pals) <= 4
        for ty in range(y0, y1, 8):
            for tx in range(0, W, 8):
                t = a[ty:ty + 8, tx:tx + 8]; cs, n = np.unique(t, return_counts=True); best = None
                for p in pals:
                    m = {c: min((K,) + tuple(p), key=lambda d: dist(c, d)) for c in cs}
                    cost = sum(dist(c, m[c]) * k for c, k in zip(cs, n))
                    if best is None or cost < best[0]: best = cost, m
                if best[0]:
                    changed.append(sum(k for c, k in zip(cs, n) if best[1][c] != c))
                    for c in cs: o[ty:ty + 8, tx:tx + 8][t == c] = best[1][c]
    return o, sum(changed)
def over(a, layer): return np.where(layer == NONE, a, layer)
def image(a, s=1): return Image.fromarray(RGB[a & 63]).resize((a.shape[1] * s, a.shape[0] * s), 0)
