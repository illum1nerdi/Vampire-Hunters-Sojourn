"""Draws the app's icon: a whip wound around a silver cross, on night blue.

    python tools/art/icon.py

Writes assets/icon and Android's layers. All of it is drawn here; nothing comes from the ROM. Sizes up to 40
have a simpler drawing with a thicker whip. Needs Pillow, and Chrome or Edge to turn the drawing into dots.

The canvas is that of an Android icon: 108 across, of which a phone shows about the middle 72. The program's
icon is that middle with rounded corners.
"""
import math
import subprocess
import sys
import tempfile
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
OUT, RES = ROOT / "assets/icon", ROOT / "android/app/src/main/res"
BROWSERS = (r"C:\Program Files\Google\Chrome\Application\chrome.exe",
            r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe", "/usr/bin/google-chrome", "/usr/bin/chromium")
LINE = "#0d0a14"
SILVER = ("#f4efe4", "#b9b2ab", "#6f6870")  # light, middle, dark
GOLD = ("#f5db98", "#c2944a", "#74501e")
RUBY = ("#ff6a5e", "#c5132a", "#6b0718")
LEATHER = ("#e0a060", "#a8622e", "#5e2f1a")
NIGHT = ("#2f4c9c", "#1b2a66", "#090d26")   # top to bottom

def f(v): return f"{v:.2f}".rstrip("0").rstrip(".").replace("-0", "0") if abs(v) < .005 else f"{v:.2f}".rstrip("0").rstrip(".")
def pts(p): return "M" + "L".join(f"{f(x)} {f(y)}" for x, y in p) + "Z"
def P(d, fill="none", line=None, w=0, more=""):
    d = d if isinstance(d, str) else pts(d)
    return f'<path d="{d}" fill="{fill}"' + (f' stroke="{line}" stroke-width="{w:g}" stroke-linejoin="miter" stroke-miterlimit="7"' if line else "") + f"{more}/>"
def G(body, x=0, y=0, r=0, s=1, sx=None): return f'<g transform="translate({x:g} {y:g}) rotate({r:g}) scale({(sx if sx is not None else s):g} {s:g})">{body}</g>'
def circle(x, y, r, fill, line=None, w=0): return f'<circle cx="{x:g}" cy="{y:g}" r="{r:g}" fill="{fill}"' + (f' stroke="{line}" stroke-width="{w:g}"' if line else "") + "/>"

# ---- the cross: pointed arms, as on Miasma's icon ----
def edge(side, L, sh, barb, head):
    k = lambda *p: " ".join(f"{f(side * p[i])} {f(p[i + 1])}" for i in range(0, len(p), 2)); t = -L
    return f"L{k(sh, -sh)}L{k(sh, t + head + 5.6)}Q{k(sh + .25, t + head + 1.8, barb, t + head)}Q{k(barb * .32, t + head * .68)} 0 {f(t)}"
def whole(L, sh, barb, head):
    t = -L; k = lambda *p: " ".join(f"{f(-p[i])} {f(p[i + 1])}" for i in range(0, len(p), 2))
    return "M0 0" + edge(1, L, sh, barb, head) + f"Q{k(barb * .32, t + head * .68, barb, t + head)}Q{k(sh + .25, t + head + 1.8, sh, t + head + 5.6)}L{k(sh, -sh)}Z"
def cross(up=21, side=20, down=41, sh=3.2, barb=7.6, head=9, metal=SILVER, gem=RUBY, line=2.4):
    a, b, c = metal; arms = ((0, up, a, b), (90, side, a, c), (180, down, c, a), (-90, side, c, a)); o = ""
    for r, n, _, _ in arms:
        o += G(P(whole(n, sh, barb, head), LINE, LINE, line), r=r)
    for r, n, l, rr in arms: o += G(P("M0 0" + edge(-1, n, sh, barb, head) + "Z", l) + P("M0 0" + edge(1, n, sh, barb, head) + "Z", rr), r=r)
    k = sh / 3.2
    return o + (stone(6.2 * k, metal) + stone(3.9 * k, gem) if gem else "")
def stone(r, m):
    q = r * .82; d = lambda r: [(0, -r), (r, 0), (0, r), (-r, 0)]
    return P(d(r), LINE) + P(d(q), m[1]) + P([(0, -q), (0, 0), (-q, 0)], m[0]) + P([(0, q), (0, 0), (q, 0)], m[2])

# ---- a braided strand along any line ----
def spline(p, n=24):
    p = [p[0]] + list(p) + [p[-1]]; o = []
    for i in range(1, len(p) - 2):
        a, b, c, d = p[i - 1:i + 3]
        for j in range(n):
            t = j / n
            o.append(tuple(.5 * (2 * b[k] + (c[k] - a[k]) * t + (2 * a[k] - 5 * b[k] + 4 * c[k] - d[k]) * t * t + (3 * b[k] - a[k] - 3 * c[k] + d[k]) * t ** 3) for k in range(len(b))))
    return o + [p[-1]]
def even(p, step):
    o, left = [p[0]], step
    for a, b in zip(p, p[1:]):
        L = math.dist(a[:2], b[:2]); at = 0
        while L - at >= left:
            at += left; left = step; t = at / L; o.append(tuple(u + (v - u) * t for u, v in zip(a, b)))
        left -= L - at
    return o
def strand(p, w0, w1, step=3.4, line=1.15, m=LEATHER, braid=True):
    """Pieces from the first point to the last, each over the one before: [(depth, svg)]."""
    p = even(p, step / 4); n = (len(p) - 1) // 4; out = []
    def nrm(i):
        a, b = p[max(i - 1, 0)], p[min(i + 1, len(p) - 1)]; dx, dy = b[0] - a[0], b[1] - a[1]; L = math.hypot(dx, dy) or 1
        return -dy / L, dx / L
    def at(i, k):
        i = max(0, min(i, len(p) - 1)); w = w0 + (w1 - w0) * i / (len(p) - 1); x, y = p[i][:2]; nx, ny = nrm(i)
        return lambda q, e=0: (x + nx * (w * q + e * (1 if q > 0 else -1)), y + ny * (w * q + e * (1 if q > 0 else -1)))
    for u in range(n):
        i = [min(u * 4 + j, len(p) - 1) for j in range(6)]; A = [at(j, 0) for j in i]; s = ""
        s += P([a(1, line) for a in A] + [a(-1, line) for a in reversed(A)], LINE)
        nx, ny = nrm(u * 4 + 2); lit = -(nx * .6 + ny * .8)
        tone = lambda v: m[0] if v > .35 else m[2] if v < -.35 else m[1]
        for q, v in ((1, lit), (-1, -lit)):
            s += P([a(0) for a in A] + [a(q) for a in reversed(A)], tone(v), tone(v), .25)
        if braid:
            B = [at(u * 4 + j, 0) for j in (0, 2, 3)]
            for q in (1, -1): s += P([B[0](q), B[1](0), B[2](0), at(u * 4 + 1, 0)(q)], m[2] if (lit if q > 0 else -lit) > -.35 else "#33170f")
        z = p[u * 4 + 2][2] if len(p[0]) > 2 else 1
        out.append((z, s))
    return out
def handle(x, y, r, L=25, w=3.6):
    """A whip's handle whose top is at x, y; r 0 hangs straight down."""
    a, b, c = GOLD; o = P([(-w - 1.2, -2), (w + 1.2, -2), (w + 1.2, L), (0, L + 9), (-w - 1.2, L)], LINE, LINE, 1)
    o += P([(-w, 1), (0, 1), (0, L), (-w, L)], "#a3202c") + P([(w, 1), (0, 1), (0, L), (w, L)], "#58101a")
    for i in range(4):
        t = 4.6 + i * (L - 8) / 4; o += P([(-w, t), (w, t + 2.6), (w, t + 4), (-w, t + 1.4)], LINE)
    for t in (-1.6, L - 2.4):
        o += P([(-w - 1.6, t), (w + 1.6, t), (w + 1.6, t + 3.6), (-w - 1.6, t + 3.6)], a, LINE, 1) + P([(0, t + .4), (w + 1.1, t + .4), (w + 1.1, t + 3.2), (0, t + 3.2)], c)
    return G(o + P([(0, L + 1.6), (w, L + 3), (0, L + 8), (-w, L + 3)], b, LINE, 1) + P([(0, L + 1.6), (0, L + 8), (-w, L + 3)], a), x, y, r)
def star(x, y, r, R=6.5):
    """The spiked head at the whip's end."""
    o = ""
    p = [(math.sin(i * math.pi / 8) * (R if i % 2 == 0 else R * .5), -math.cos(i * math.pi / 8) * (R if i % 2 == 0 else R * .5)) for i in range(16)]
    o += P(p, LINE, LINE, 2.2)
    for i in range(0, 16, 2):
        a = i * math.pi / 8 + math.radians(r)
        for q in (-1, 1):
            t = a + q * .4; v = -math.sin(t) * .6 + math.cos(t) * .8
            o += P([(0, 0), p[i], p[(i + q) % 16]], SILVER[0] if v > .35 else SILVER[2] if v < -.35 else SILVER[1])
    return G(o + circle(0, 0, R * .3, RUBY[1], LINE, .8), x, y, r)

# ---- the icon ----
def wound(s, body):
    """The whip's pieces behind the cross, the cross, and the pieces before it."""
    return "".join(v for z, v in s if z <= -.6) + body + "".join(v for z, v in sorted(s, key=lambda q: q[0]) if z > -.6)
def helix(first, last, a, turns, foot, rise, sway, n=50):
    """A line up around the cross, with its depth: 1 in front, -1 behind."""
    o = []
    for i in range(n + 1):
        t = i / n * turns * 2 * math.pi; o.append((54 - a * math.cos(t), foot - i / n * rise - sway * math.sin(2 * t), math.sin(t)))
    return spline(first + o + last, 8)
def fit(b, s, dy): return G(b, 54 * (1 - s), 54 * (1 - s) + dy, s=s)
def large(round_=False):
    """round_: the whip's ends drawn in, so that a round icon keeps them."""
    (hx, hy, L), (x, y), foot, rise = ((39, 75, 8.5), (74, 27.5), 73, 26) if round_ else ((36, 78.5, 11), (78, 23), 76, 28)
    p = helix([(hx - 4, hy + 3.5, 1), (hx + 1, hy - 1, 1)], [(68, 40, 1), (x - 3, y + 8, 1), (x, y, 1)], 10.5, 2.5, foot, rise, .8)
    o = wound(strand(p, 2.7, 1.8, step=2.8), G(cross(23, 25, 47, 4, 8.6, 10), 54, 40))
    return fit(o + handle(hx, hy, 50, L, 3.6) + star(x + .5, y - 1, 15, 7), .85, .5)
def small(round_=False):
    (hx, hy), (x, y), foot = ((39, 77), (77, 32), 78) if round_ else ((36, 80), (82, 27), 80)
    p = helix([(hx - 6, hy + 6, 1), (hx, hy + 1, 1)], [(73, 45, 1), (x - 2.5, y + 8, 1), (x, y, 1)], 12, 1.5, foot, 24, 1, 40)
    gem = P([(0, -7), (7, 0), (0, 7), (-7, 0)], RUBY[1], LINE, 2.4)
    o = wound(strand(p, 3.6, 2.9, step=2.8, line=1.8, braid=False), G(cross(24, 26, 50, 5, 10, 11, gem=None, line=3.4) + gem, 54, 41))
    grip = P([(-5, 0), (5, 0), (5, 9), (0, 15), (-5, 9)], GOLD[0], LINE, 2.6) + P([(0, 0), (5, 0), (5, 9), (0, 15)], GOLD[1])
    return fit(o + G(grip, hx, hy, 48) + star(x, y - 1, 15, 9), .88, -.5)

# ---- the files ----
def render(body, view, size):
    """The part of the canvas from view to 108 - view, with nothing behind it."""
    browser = next((b for b in BROWSERS if Path(b).is_file()), None)
    if not browser: sys.exit("no Chrome or Edge to draw with")
    span = 108 - 2 * view
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as tmp:
        page, shot = Path(tmp) / "icon.html", Path(tmp) / "icon.png"
        page.write_text(f'<body style="margin:0;overflow:hidden"><svg xmlns="http://www.w3.org/2000/svg" width="{size}" height="{size}"'
                        f' viewBox="{view} {view} {span} {span}">{body}</svg>', encoding="utf-8")
        subprocess.run([browser, "--headless=new", "--disable-gpu", "--hide-scrollbars", "--force-device-scale-factor=1",
                        "--default-background-color=00000000", f"--user-data-dir={tmp}/profile", f"--window-size={size},{size}",
                        f"--screenshot={shot}", page.as_uri()], check=True, capture_output=True, timeout=120)
        with Image.open(shot) as im: return im.convert("RGBA")
def sky(corners):
    stops = "".join(f'<stop offset="{p}" stop-color="{c}"/>' for p, c in zip((0, .5, 1), NIGHT))
    return (f'<linearGradient id="night" x1="0" y1="18" x2="0" y2="90" gradientUnits="userSpaceOnUse">{stops}</linearGradient>'
            + ('<rect x="18" y="18" width="72" height="72" rx="14" fill="url(#night)"/>' if corners else '<rect width="108" height="108" fill="url(#night)"/>'))
def one_color(im):
    """Android's themed icon: the shapes in white, the dark lines between them left out."""
    r, g, b, a = im.split()
    light = Image.merge("RGB", (r, g, b)).convert("HSV").getchannel("V").point(lambda v: max(0, min(255, (v - 35) * 6)))
    out = Image.new("RGBA", im.size, "white"); out.putalpha(Image.composite(light, Image.new("L", im.size, 0), a)); return out

if __name__ == "__main__":
    big, little = render(sky(True) + large(), 18, 1024), render(sky(True) + small(), 18, 1024)
    sizes = {n: (little if n <= 40 else big).resize((n, n), Image.LANCZOS) for n in (16, 20, 24, 32, 40, 48, 64, 128, 192, 256)}
    sizes[256].save(OUT / "256.png", optimize=True)
    windows = [n for n in sizes if n != 192]
    sizes[256].save(OUT / "VampireHuntersSojourn.ico", sizes=[(n, n) for n in windows], append_images=[sizes[n] for n in windows])
    dots = RES / "mipmap-xxxhdpi"
    sizes[192].save(dots / "ic_launcher.png", optimize=True)
    # Each phone cuts its own shape out of these; no shape cuts into the middle 66.
    layer = lambda body: render(body, 0, 1728).resize((432, 432), Image.LANCZOS)
    layer(sky(False)).convert("RGB").save(dots / "ic_launcher_background.png", optimize=True)
    layer(fit(large(True), .875, 0)).save(dots / "ic_launcher_foreground.png", optimize=True)
    one_color(render(fit(small(True), .87, 0), 0, 1728)).resize((432, 432), Image.LANCZOS).save(dots / "ic_launcher_monochrome.png", optimize=True)
