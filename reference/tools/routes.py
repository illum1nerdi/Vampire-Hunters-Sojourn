"""Plays the game with many different made-up players, to find code the translation missed and
places where it behaves unlike the original's code.

usage: routes.py PLAY ROM FOLDER [COUNT] [FRAMES] [SEEDS_FILE]

Each starts in another area. Its button presses go to FOLDER. Runs the translated code against the interpreter. With
a seeds file, adds the missed code's addresses to it; build again and rerun until there are none.
"""
import os
import pathlib
import random
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

play, rom, folder = pathlib.Path(sys.argv[1]).resolve(), sys.argv[2], pathlib.Path(sys.argv[3])
count = int(sys.argv[4]) if len(sys.argv) > 4 else 2 * 94
frames = int(sys.argv[5]) if len(sys.argv) > 5 else 20000
seeds = pathlib.Path(sys.argv[6]) if len(sys.argv) > 6 else None
folder.mkdir(parents=True, exist_ok=True)
# How many places each kind of area has, and parts each of them: towns, mansions, and so on.
PARTS = [[1] * 10 + [2, 1, 1, 2, 2, 2, 2, 2, 1, 3, 1, 1, 1, 1], [1, 1, 1, 1, 1, 1, 4, 2, 2, 4, 2], [4, 1, 1, 4, 2, 2, 1, 3, 4, 3], [2, 1, 2, 4, 1], [2, 2, 1, 2], [2]]
AREAS = [(kind, place, part) for kind, places in enumerate(PARTS) for place, parts in enumerate(places) for part in range(parts)]
START = ["60 START", "70 -", "200 START", "210 -"]


def route(n):
    rng = random.Random(n)
    lines, frame = list(START), 460
    ahead = "RIGHT" if (n + n // len(AREAS)) % 2 else "LEFT"
    while frame < frames:
        roll = rng.random()
        # Mostly on in one direction, with jumps and the whip; stairs, menus and talk now and then.
        way = ahead if roll < 0.62 else rng.choice(["LEFT", "RIGHT", "UP", "DOWN", f"UP+{ahead}", f"DOWN+{ahead}"])
        end = frame + rng.randint(20, 160)
        while frame < end:
            lines += [f"{frame} {way}+{rng.choice(['A', 'B', 'B', 'A+B'])}", f"{frame + 6} {way}"]
            frame += rng.randint(12, 40)
        if rng.random() < 0.05:
            for button in ["START", "DOWN", "SELECT", *rng.choices(["UP", "DOWN", "LEFT", "RIGHT", "A", "B", "SELECT"], k=6), "START"]:
                lines += [f"{frame} {button}", f"{frame + 6} -"]
                frame += 24
    return lines


def run(n):
    name = folder / f"route{n:02}"
    name.with_suffix(".txt").write_text("\n".join(route(n)) + "\n")
    missed = name.with_suffix(".missed")
    missed.unlink(missing_ok=True)
    pokes = []
    for at, value in zip(("30", "50", "51"), AREAS[n % len(AREAS)]):
        pokes += ["--poke", "230", "420", at, f"{value:X}"]
    done = subprocess.run([play, rom, "--against", "--frames", str(frames), "--input", name.with_suffix(".txt"), "--missed", missed,
                           "--shot", str(frames - 1), name.with_suffix(".bmp"), *pokes], capture_output=True, text=True)
    return done.returncode, (done.stdout + done.stderr).strip(), missed.read_text().split() if missed.exists() else []


with ThreadPoolExecutor(os.cpu_count()) as pool:
    results = list(pool.map(run, range(count)))
found, bad = set(), 0
for n, (code, said, missed) in enumerate(results):
    if code or missed:
        print(f"route {n:02} {AREAS[n % len(AREAS)]}: {said}")
    bad += code != 0
    found.update(missed)
print(f"{count} routes, {bad} bad, {len(found)} addresses not translated")
if seeds and found:
    old = seeds.read_text().splitlines() if seeds.exists() else ["# Code that is reached in play but not found by following the program (addresses only)."]
    keep = [line for line in old if line.startswith("#")]
    seeds.parent.mkdir(exist_ok=True)
    seeds.write_text("\n".join(keep + sorted({line for line in old if line and not line.startswith("#")} | found)) + "\n", newline="\n")
sys.exit(bad > 0)
