"""Compares our translation with the one that nesrecomp makes, picture by picture.

usage: crosscheck.py PLAY NESRECOMP_BUILD ROM.nes INPUT FRAMES FOLDER

Both play the same button presses. It compares RAM, sprites, the scene's tiles and the picture.
reference/README.md tells how to build the other one.
"""
import os
import pathlib
import struct
import subprocess
import sys

RAM, OAM, NAMES, COLORS, DOTS = 2048, 256, 2048, 32, 256 * 240


def theirs(path):
    with open(path, "rb") as f:
        f.read(12)
        while len(head := f.read(36)) == 36:
            n, _, _, ram, ciram, cart, chr_, picture, audio = struct.unpack("<9I", head)
            colors, oam = f.read(32), f.read(256)
            memory, names = f.read(ram), f.read(ciram)
            f.read(cart + chr_)
            dots = bytes(v & 63 for v in struct.unpack(f"<{picture // 2}H", f.read(picture)))
            f.read(audio)
            yield memory, oam, names[:NAMES], dots


def ours(path):
    size = RAM + OAM + NAMES + COLORS + DOTS
    with open(path, "rb") as f:
        while len(d := f.read(size)) == size:
            yield d[:RAM], d[RAM:RAM + OAM], d[RAM + OAM:RAM + OAM + NAMES], d[-DOTS:]


def main():
    play, other, rom, keys, frames, folder = sys.argv[1:7]
    folder = pathlib.Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    a, b = folder / "ours.log", folder / "theirs.log"
    subprocess.run([os.path.abspath(play), rom, "--input", keys, "--frames", frames, "--log", a], check=True)
    subprocess.run([os.path.abspath(other), os.path.abspath(rom), "--headless", "--ram-init", "zeros", "--frames", frames, "--input", os.path.abspath(keys), "--frame-log", os.path.abspath(b)],
                   check=True, capture_output=True, env={**os.environ, "SDL_AUDIODRIVER": "dummy"})
    mine, refs = list(ours(a)), list(theirs(b))
    print(len(mine), "pictures of ours,", len(refs), "of theirs")
    for part, name in enumerate(("RAM", "sprites", "tiles", "picture")):
        # The two write their logs at other moments of a picture, so one may be a picture ahead.
        def differ(x, y):
            skip = {0x2E, *range(0x1E0, 0x200)} if part == 0 else ()  # the random number, and the stack
            return [k for k in range(min(len(x), len(y))) if x[k] != y[k] and k not in skip] if x != y else []

        def pairs(shift):
            return [(i, x[part], refs[i + shift][part]) for i, x in enumerate(mine) if i >= 10 and i + shift < len(refs)]

        shift = max(range(-3, 4), key=lambda s: sum(not differ(x, y) for _, x, y in pairs(s)[::7]))
        bad = [(i, x, y, d) for i, x, y in pairs(shift) if (d := differ(x, y))]
        total = len(pairs(shift))
        print(f"{name}: {total - len(bad)} of {total} the same (theirs {shift:+d} pictures)")
        for i, x, y, at in bad[::max(1, len(bad) // 6)]:
            print(f"   picture {i}: {len(at)} differ, first at", [f"{k:X}: {x[k]:02X} {y[k]:02X}" for k in at[:6]])
    a.unlink(), b.unlink()


if __name__ == "__main__":
    main()
