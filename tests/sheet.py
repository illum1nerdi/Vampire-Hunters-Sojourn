"""Puts pictures side by side on one, to look at many at once.

usage: sheet.py OUT.png PICTURE...
"""
import sys

from PIL import Image

pictures = [Image.open(p).convert("RGB") for p in sys.argv[2:]]
across = min(4, len(pictures))
w, h = max(p.width for p in pictures) + 4, max(p.height for p in pictures) + 4
sheet = Image.new("RGB", (w * across, h * ((len(pictures) + across - 1) // across)), (255, 0, 255))
for i, p in enumerate(pictures):
    sheet.paste(p, (i % across * w, i // across * h))
sheet.save(sys.argv[1])
