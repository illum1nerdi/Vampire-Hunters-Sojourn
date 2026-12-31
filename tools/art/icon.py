"""Cuts the app's icon out of the picture of the road: the castle before the moon.

    python tools/art/icon.py

Reads assets/road.png, which tools/art/road.py draws, and writes assets/icon and Android's copies.
Larger sizes repeat the picture's dots, smaller ones mix them. Needs Pillow.
"""
import os

from PIL import Image

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../..")
OUT, RES = os.path.join(ROOT, "assets/icon"), os.path.join(ROOT, "android/app/src/main/res/mipmap-xxxhdpi")
SCALE = 4        # of road.png
CASTLE = (180, 127)  # the middle, in dots


def cut(dots):
    x, y = CASTLE[0] - dots // 2, CASTLE[1] - dots // 2
    return ROAD.crop((x, y, x + dots, y + dots))


def sized(picture, size):
    return picture.resize((size, size), Image.NEAREST if size >= picture.width else Image.BOX)


road = Image.open(os.path.join(ROOT, "assets/road.png")).convert("RGB")
ROAD = road.resize((road.width // SCALE, road.height // SCALE), Image.NEAREST)
os.makedirs(OUT, exist_ok=True)
os.makedirs(RES, exist_ok=True)
icon = cut(64)
sizes = {n: sized(icon, n) for n in (16, 24, 32, 48, 64, 128, 192, 256)}
sizes[256].save(os.path.join(OUT, "256.png"))
small = [sizes[n] for n in (16, 24, 32, 48, 64, 128)]
sizes[256].save(os.path.join(OUT, "VampireHuntersSojourn.ico"), sizes=[(p.width, p.width) for p in small] + [(256, 256)], append_images=small)
sizes[192].save(os.path.join(RES, "ic_launcher.png"))
# Each phone cuts its own shape out of the middle of this one.
sized(cut(108), 432).save(os.path.join(RES, "ic_launcher_background.png"))
