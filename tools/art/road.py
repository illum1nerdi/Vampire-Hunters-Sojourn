"""Draws the hunter on the road to the castle: assets/road.png for the readme, and src/game/road.c, which
stands behind the box of the first start.

    python tools/art/road.py

All of it is drawn here, the lettering too; nothing comes from the ROM. The picture keeps to the MMC5's
limits: each 8x8 tile has one of four palettes of three colors over black, and the hunter is sprites.
Needs numpy and Pillow.
"""
from draw import *

# ---- the name ----
def lit(m): return rim(m, 0, 1) | rim(m, 1, 0)
def dark(m): return rim(m, 0, -1) | rim(m, -1, 0)
def two(small_y, big_y, size=.9, big=1.45, dx=0):
    a, ca, e = write("Vampire Hunter's", 0, small_y, size, 2.6, 1.15); x = (W - e) / 2 + 1
    a, ca, _ = write("Vampire Hunter's", x, small_y, size, 2.6, 1.15)
    b, cb, e = write("Sojourn", 20, big_y, big, 2.5, 1.0); x = 20 + (W - 20 - e) / 2 + dx
    b, cb, _ = write("Sojourn", x, big_y, big, 2.5, 1.0)
    return a, ca, b, cb
def bands(m, base, h, cols):
    """Whole lines of color from the foot up: (part of the height, color)."""
    o = np.full((H, W), NONE, np.uint8); k = (base - yy) / h
    for top, c in reversed(cols): o[m & (k < top)] = c
    return o
def put(o, m, c): o[m] = c
def name():       # silver, with red capitals
    o = np.full((H, W), NONE, np.uint8); a, ca, b, cb = two(34, 82, dx=-19)
    for m, cap, base, h in ((a, ca, 34, 25), (b, cb, 82, 41)):
        g = grow(m); g2 = grow(g, False); put(o, grow(g2), K); put(o, g2, 0x06 if m is b else K); put(o, g, K)
        f = bands(m, base, h, [(.12, 0x00), (.42, 0x10), (9, 0x20)]); o = over(o, f)
        put(o, m & dark(m) & (o == 0x20), 0x10)
        put(o, cap, 0x16); put(o, cap & (base - yy < h * .22), 0x06); put(o, cap & lit(cap) & (base - yy > h * .3), 0x26)
    return o

# ---- the scene ----
def tree(base, h, seed, lean=0, w=9, spread=1.):
    """A bare tree: a trunk, and limbs that fork."""
    r = np.random.default_rng(seed); m = np.zeros((H, W), bool)
    def go(x, y, ang, L, w, d):
        nonlocal m
        pts = [(x, y)]
        for _ in range(3):
            ang += r.uniform(-.28, .28); x += np.sin(ang) * L / 3; y -= np.cos(ang) * L / 3; pts.append((x, y))
        m |= limb(pts, w, w * .62)
        if d == 0 or w < .8: return
        for s in ((-1, 1) if r.random() < .8 else (-1, 1, .2)): go(x, y, ang + s * r.uniform(.4, .85) * spread, L * r.uniform(.6, .82), w * .58, d - 1)
    x, y = base; m |= poly((x - w, y + 1), (x - w * .45, y - 7), (x + w * .45, y - 7), (x + w, y + 1))
    go(x, y - 3, lean, h * .42, w, 5); return m
def tower(x0, x1, top, base, teeth=True, roof=0):
    m = rect(x0, top, x1, base) | rect(x0 - 1, top, x1 + 1, top + 5)
    if teeth:
        for x in range(x0 - 1, x1 + 1):
            if (x - x0 + 1) % 4 < 2: m |= rect(x, top - 2, x + 1, top)
    if roof: m |= poly((x0 - 2, top), ((x0 + x1) / 2, top - roof), (x1 + 2, top)); m |= rect((x0 + x1) // 2, top - roof - 3, (x0 + x1) // 2 + 1, top)
    return m
def castle(x, y, s=1.):
    """The count's castle, half fallen in. x, y: the middle of its foot."""
    X = lambda v: int(round(x + v * s)); Y = lambda v: int(round(y - v * s)); T = lambda a, b, t, **k: tower(X(a), X(b), Y(t), Y(0), **k)
    m = T(-34, -27, 22, roof=0) | T(-25, -14, 16) | T(-16, -8, 34, roof=int(12 * s), teeth=False) | T(-9, 9, 26) | T(-5, 5, 46, roof=int(15 * s), teeth=False) | T(10, 17, 36) | T(16, 28, 14) | T(27, 34, 27, roof=int(10 * s), teeth=False)
    m |= limb([(X(-8), Y(40)), (X(-4), Y(36))], 2, 2)
    m &= ~poly((X(24), Y(17)), (X(17), Y(17)), (X(20), Y(8)))            # a breach in the wall
    m &= ~poly((X(10), Y(39)), (X(14), Y(39)), (X(10), Y(31)))
    return m, [(X(-12), Y(29)), (X(0), Y(38)), (X(0), Y(20)), (X(30), Y(20)), (X(-30), Y(14))]
def stars(a, y1, seed, n=46):
    r = np.random.default_rng(seed)
    for _ in range(n): a[int(r.integers(4, y1)), int(r.integers(0, W))] = [0x00, 0x00, 0x10, 0x0C][int(r.integers(0, 4))]
MOON = (182, 127, 28)
NOISE = noise(5, 2, 34, oct=3)
def night(t):
    a = blank(); stars(a, 130, 3)
    mx, my, r = MOON; d = np.hypot(xx - mx, yy - my); m = d < r
    a[(d < r + 2) & ~m] = K
    a[m] = 0x37; lit_ = np.hypot(xx - mx + 5, yy - my + 5) < r - 2; a[m & ~lit_] = 0x10
    for ex, ey, er in ((-14, -9, 6), (7, -16, 4), (-4, 4, 4), (12, 2, 6), (-18, 6, 3)):
        c = np.hypot(xx - mx - ex, (yy - my - ey) * 1.2); a[m & (c < er)] = 0x10
        a[m & (np.abs(c - er) < .7) & (yy < my + ey)] = 0x00
    # clouds, one dot a frame to the left; thicker toward the ground
    n = np.roll(NOISE, -t, 1); n = np.hstack([n, n]); lvl = .74 - np.clip((yy - 92) / 70, 0, 1) * .33 
    cl = (n > lvl) & (yy > 98); cl |= yy > 166
    top = cl & ~shift(cl, 0, 1); near = d < r + 26
    thick = (n > lvl + .09) & cl
    a[cl] = 0x0C; a[thick & ~near] = K
    a[thick & (yy > 150)] = 0x0C
    a[top & near] = 0x10; a[shift(top, 0, 1) & cl & (d < r + 12)] = 0x1C; a[top & ~near] = 0x1C
    return a
def land():
    """Everything before the sky, NONE where that shows. Black shapes with an edge toward the moon."""
    o = np.full((H, W), NONE, np.uint8)
    xs = np.arange(0, 257, 4); r = np.random.default_rng(4)
    ridge = np.interp(xs, [0, 60, 104, 132, 146, 212, 230, 256], [186, 182, 181, 167, 153, 151, 162, 172]) + r.uniform(-1.5, 1.5, len(xs))
    hill = poly(*zip(xs, ridge), (256, 240), (0, 240))
    c, win = castle(180, 154, .98)
    for m in (c | hill,): o[m] = K
    e = (rim(c, 0, 1) | rim(c, 1, 0)) & ~hill; o[e] = 0x0C
    n = noise(9, 9, 24, 256); rock = hill & (yy < 200) & (xx > 104); v = yy - np.interp(xx[0], xs, ridge)
    o[rock & (n + np.sin(xx * .5 + v * .35) * .1 > .56)] = 0x0C; o[rock & (v < 2)] = 0x1C
    o[rock & (v < 22) & (n + np.sin(xx * .5 + v * .35) * .12 > .69)] = 0x1C
    # firs along the foot of the hill
    for i in range(46):
        x = r.uniform(-4, 260); y = r.uniform(188, 200) if x > 108 else r.uniform(186, 196); h = r.uniform(13, 24)
        f = np.zeros((H, W), bool)
        for k in range(4): f |= poly((x - h * .09 * (k + 1.3), y - h + h * .27 * (k + 1)), (x, y - h + h * .2 * k), (x + h * .09 * (k + 1.3), y - h + h * .27 * (k + 1)))
        f |= rect(int(x), int(y - 4), int(x) + 1, int(y) + 4); o[f] = K; o[rim(f, -1, 0) & (n > .5)] = 0x0C
    o[(yy > 194)] = K
    return o, win
HAND = (74, 178)
def ground(o, flick):
    """The road, and the torch's round pool of light on it."""
    quiet = ((xx - 190) / 78) ** 4 + ((yy - 220) / 15) ** 4 < 1
    n = noise(21, 26, 90, 256); n2 = noise(22, 10, 60, 256)
    mid = np.interp(np.arange(H), [194, 206, 222, 240], [158, 128, 82, 46]); half = np.interp(np.arange(H), [194, 206, 222, 240], [4, 14, 32, 58])
    g = yy > 194; way = g & (np.abs(xx - mid[:, None]) < half[:, None] + (n - .5) * 12)
    cx, cy = 60, 214; d = np.hypot((xx - cx) / 1.0, (yy - cy) * 2.35) + (n2 - .5) * 9 - flick
    ruts = way & (np.abs(np.abs(xx - mid[:, None]) - half[:, None] * .5) < half[:, None] * .1 + 1)
    stone = n > .60; low = n < .40
    o[g] = K; o[g & ~way & (n > .69)] = 0x0C; o[way & ~ruts & (n > .40)] = 0x0C; o[way & (n > .66)] = 0x1C
    for r, face, up, dn in ((74, 0x07, 0x07, K), (54, 0x07, 0x17, K), (31, 0x17, 0x27, 0x07)):
        z = g & (d < r); o[z] = face; o[z & stone] = up; o[z & (low | ruts)] = dn
        if r == 74: o[z & (n < .53)] = K
        if r == 54: o[z & (n < .44)] = K
    o[quiet & g & (d > 74)] = K
    return o
def near_tree(o, flick):
    t = tree((10, 236), 160, 14, .05, 15, .9) & (yy > 98); o[t] = K
    d = np.hypot(xx - HAND[0], yy - HAND[1]) - flick
    e = (rim(t, -1, 0) | rim(t, 0, -1)); o[e & (d < 96)] = 0x07; o[e & (d < 74)] = 0x17
    bark = t & ~e & (d < 78) & (noise(33, 40, 24, 256) > .55); o[bark] = 0x07
    e2 = rim(t, 0, 1) & (d >= 96); o[e2] = 0x0C
    return o
def hunter(t, x=60, foot=222):
    """From behind and to the right: hat, cloak, whip at the belt, torch held up."""
    o = np.full((H, W), NONE, np.uint8); P = lambda *q: poly(*[(x + a, foot - b) for a, b in q]); s = np.sin(t * np.pi / 4)
    w = lambda k: np.sin(t * np.pi / 4 - k) * 1.6
    boots = P((-6, 0), (-6, 9), (-1, 10), (-1, 0)) | P((1, 1), (1, 10), (6, 10), (7, 1))
    cloak = P((-5, 33), (5, 33), (8, 26), (8, 12), (6 + w(1), 5), (0 + w(1.6), 6), (-6 + w(2), 3), (-13 + w(2.6) * 1.5, 5), (-10 + w(1.8), 14), (-8, 26))
    arm = limb([(x + 5, foot - 29), (x + 11, foot - 28), (x + 13, foot - 38)], 5, 4)
    head = disc(x + .5, foot - 37, 4.2, 5); hair = P((-4, 38), (4, 38), (5, 31), (-5, 30))
    hat = P((-11, 39.5), (-5, 42), (-4, 49), (0, 48), (4, 50), (5, 42), (12, 41), (5, 39), (-4, 38))
    o[boots] = 0x07; o[boots & rim(boots, -1, 0)] = 0x17
    o[cloak] = 0x06; o[cloak & (xx < x - 2)] = K; o[cloak & (xx < x - 2) & rim(cloak, 1, 0)] = 0x06
    for k in (-9, -5, 1, 5): 
        f = np.abs(xx - x - k * (.6 + (foot - 26 - (foot - yy)) * 0 + np.clip((33 - (foot - yy)) / 40, 0, 1)) - .5 * w(k * .3)) < .6
        o[cloak & f & (foot - yy < 28)] = K if k > -4 else 0x06
    o[cloak & (rim(cloak, -1, 0))] = 0x16; o[cloak & shift(rim(cloak, -1, 0), -1, 0) & (yy < foot - 10)] = 0x16
    o[head | hair] = 0x07; o[hair & rim(head | hair, -1, 0)] = 0x17
    o[hat] = 0x07; o[hat & (rim(hat, -1, 0) | rim(hat, 0, 1)) & (xx > x)] = 0x27; o[hat & (yy < foot - 42) & (yy > foot - 44)] = 0x17; o[hat & (yy > foot - 40) & (xx > x - 6)] = K
    o[arm] = 0x06; o[arm & (rim(arm, -1, 0) | rim(arm, 0, 1))] = 0x16
    body = o != NONE; edge = grow(body, False) & ~body; o[edge] = K
    tx, ty = x + 13, foot - 40; stick = limb([(tx, ty + 8), (tx + 1, ty - 5)], 2.4, 2.4); o[stick] = 0x17; o[limb([(tx, ty + 1), (tx, ty + 3)], 4, 4)] = 0x27
    return over(o, flame(t, tx + 1, ty - 5))
def flame(t, x, y, s=1.):
    o = np.full((H, W), NONE, np.uint8); k = [0, 1.6, -.8, .9, -1.5, .5, 1.1, -1.2][t % 8]; h = [15, 13, 16, 14, 15, 12, 16, 14][t % 8]
    for sc, c in ((1, 0x16), (.7, 0x27), (.4, 0x37)):
        a = s * sc; m = poly((x - 3.6 * a, y), (x - 4.4 * a, y - 4 * a), (x - 1.6 * a + k * .4, y - h * .62 * a), (x + k * a, y - h * a), (x + 2.2 * a + k * .3, y - h * .55 * a), (x + 4.4 * a, y - 4 * a), (x + 3 * a, y + 1)); o[m] = c
    return o
def bat(o, x, y, f, c=0x00):
    A = [["#...#....", "##.##...#", ".#######.", "..#.#...."], [".........", "...#.#...", "#########", "##..#..##"], ["....#....", "..#####..", ".##.#.##.", ".#.....#."], [".........", "...#.#...", "#########", "##..#..##"]][f % 4]
    for j, r in enumerate(A):
        for i, ch in enumerate(r):
            if ch == "#" and 0 <= x + i < W: o[y + j, x + i] = c
BANDS = [(0, 96, [(0x06, 0x16, 0x26), (0x00, 0x10, 0x20), (0x16, 0x10, 0x20), (0x06, 0x10, 0x20)]),
          (96, 144, [(0x37, 0x10, 0x00), (0x0C, 0x1C, 0x10), (0x37, 0x10, 0x0C), (0x07, 0x17, 0x0C)]),
          (144, 192, [(0x37, 0x10, 0x0C), (0x0C, 0x1C, 0x10), (0x07, 0x17, 0x0C)]),  # the fourth is the menu's
          (192, 240, [(0x07, 0x17, 0x27), (0x0C, 0x00, 0x1C), (0x07, 0x17, 0x0C)])]


def picture():
    o, windows = land(); a = over(night(0), near_tree(ground(o, 0), 0))
    for x, y in windows: a[y:y + 3, x:x + 2] = 0x37
    a, _ = fit(over(a, name()), BANDS); s = hunter(0)
    for i in range(3): bat(s, int(214 - i * 11 + 6 * np.sin(i)), int(104 + i * 6 + 7 * np.sin(i * 2)), i)
    return over(a, s)

# ---- for the first start ----
LIGHT = 96                      # above this line it is as bright as ever, below it a row darker
BOX = 16, 100, 240, 228         # nothing is seen there
def darker(a): return np.where(a == K, K, np.where(a >= 0x20, a - 16, np.where((a >= 0x10) & (a & 15 > 0), a - 16, np.where(a == 0x10, 0x00, K)))).astype(np.uint8)
def behind(a):
    o = a.copy(); o[LIGHT:] = darker(a[LIGHT:]); x0, y0, x1, y1 = BOX; o[y0:y1, x0:x1] = K; return o
def runs(a):
    v = a.ravel(); at = 0
    while at < len(v):
        n = 1
        while n < 255 and at + n < len(v) and v[at + n] == v[at]: n += 1
        yield n, int(v[at]); at += n
if __name__ == "__main__":
    root = here / "../.."; a = picture()
    (root / "assets").mkdir(exist_ok=True)
    image(a, 4).quantize(32, dither=0).save(root / "assets/road.png", optimize=True)
    b = [x for run in runs(behind(a)) for x in run]
    rows = "\n".join("    " + ", ".join(map(str, b[i:i + 32])) + "," for i in range(0, len(b), 32))
    (root / "src/game/road.c").write_text(f"""/* The road to the castle, behind the box of the first start. Made by tools/art/road.py, which draws it;
 * nothing in it comes from the ROM. Runs along the rows: how many dots, and their color. */
#include "road.h"

const uint8_t road_runs[] = {{
{rows}
}};
const size_t road_size = sizeof road_runs;
""", encoding="utf8", newline="\n")
