"""Plays the original and the new game with the same buttons and compares each step of them.

usage: compare.py PLAY SIM ROM [--walks N] [--seed S] [--steps N] [--at KIND.AREA.SECTION] [--pictures FOLDER]

PLAY and SIM are build/play and build/sim. Each walk presses buttons at random, in a way that gets
somewhere. The original's people and enemies are kept away and its clock stands still, as the new
game doesn't have those yet. Prints the first difference of each walk's steps, how many of its
pictures are the same, and with --pictures saves the most different one of each walk.
"""
import argparse, os, random, struct, subprocess, sys, tempfile

RAM, FRAME = 2048, 2048 + 256 + 2048 + 32 + 61440
PICTURE = FRAME - 61440
WIDTH, HEIGHT = 256, 240
STATE = '<BBBBBBHBHBBBBBhhBBBBBBBBBBBB'
NAMES = ('mode dark dying kind area section view_x view_x_part view_y view_y_part x x_part y y_part speed_x speed_y state figure right '
         'whip whip_x whip_y whip_end whip_end_x whip_end_y health lives flash').split()
STEP = 40 + WIDTH * HEIGHT
MODES = {8: 1, 10: 2, 2: 3, 0: 4, 1: 4, 3: 0}
# The original has bits of other rows, or their colors, at the very top and bottom, outside of
# these lines.
FIRST_LINE, END_LINE = 13, 229
START = 480  # the picture by which the first town can be seen

# Outdoors, by kind and area: the first town and the ways that lead out of it, and a few more
# for the kinds of ground they have.
PLACES = ['0.0.0', '0.0.128', '2.0.0', '2.0.1', '2.0.2', '2.0.3', '2.0.131', '2.7.128', '2.7.1', '2.7.2', '2.7.130']


def f_colors(frame):
    return frame * FRAME + PICTURE - 32


def crowded(sprites):
    """Whether the console leaves some out, as there are more than eight of them on a line."""
    lines = [0] * 256
    for i in range(0, 256, 4):
        if sprites[i] < 0xEF:
            for y in range(sprites[i], min(sprites[i] + 16, 256)):
                lines[y] += 1
    return max(lines) > 8


def signed(v):
    return v - 65536 if v & 0x8000 else v


def original_state(r):
    """The same facts from the original's memory."""
    word = lambda high, low: r[high] << 8 | r[low]
    s = dict(kind=r[0x30], area=r[0x50], section=r[0x51], view_x=word(0x54, 0x53), view_x_part=r[0x52], view_y=r[0x57] * 224 + r[0x56],
             view_y_part=r[0x55], x=r[0x348], x_part=r[0x35A], y=r[0x324], y_part=r[0x336], speed_x=signed(word(0x6D, 0x6C)),
             speed_y=signed(word(0x36C, 0x37E)), state=r[0x3D8], figure=r[0x300], right=int(r[0x420] != 0), whip=r[0x301], whip_x=r[0x349],
             whip_y=r[0x325], whip_end=r[0x302], whip_end_x=r[0x34A], whip_end_y=r[0x326], health=r[0x80], lives=r[0x31])
    return s


def walk(rng, steps):
    """Buttons for so many pictures: runs in one direction for a while, with jumps, whips and stairs."""
    right, left, down, up, whip, jump = 1, 2, 4, 8, 64, 128
    out, way = [], rng.choice([right, left])
    while len(out) < steps:
        what = rng.random()
        if what < 0.12:
            way = right + left - way
        if what < 0.5:
            out += [way] * rng.randint(5, 90)
        elif what < 0.7:
            out += [way | jump] * rng.randint(1, 30) + [way] * rng.randint(0, 40)
        elif what < 0.76:
            out += [jump] + [rng.choice([0, right, left, whip])] * rng.randint(1, 30)
        elif what < 0.84:
            out += [rng.choice([0, way, down, down | way, way | jump]) | whip] * rng.randint(1, 4) + [rng.choice([0, way, down])] * rng.randint(0, 25)
        elif what < 0.89:
            out += [down] * rng.randint(1, 60)
        elif what < 0.96:
            out += [rng.choice([up, up, down])] * rng.randint(20, 160)
        else:
            out += [rng.choice([0, 1, 2, 4, 8, 9, 5, 64, 65, 128, 129, 66, 130, 68, 72])] * rng.randint(1, 20)
    return out[:steps]


def names_of(buttons):
    found = [n for i, n in enumerate(['RIGHT', 'LEFT', 'DOWN', 'UP', 'START', 'SELECT', 'B', 'A']) if buttons >> i & 1]
    return '+'.join(found) or '-'


def save_picture(path, pictures):
    from PIL import Image
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'reference', 'tools'))
    colors = []
    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'src', 'platform', 'colors.c')) as f:
        import re
        colors = [int(c, 16) for c in re.findall(r'0x([0-9A-Fa-f]{6})', f.read())]
    out = Image.new('RGB', (WIDTH * len(pictures), HEIGHT))
    for i, p in enumerate(pictures):
        one = Image.new('RGB', (WIDTH, HEIGHT))
        one.putdata([((c := colors[d & 63]) >> 16, c >> 8 & 255, c & 255) for d in p])
        out.paste(one, (WIDTH * i, 0))
    out.save(path)


def run(args, place, buttons, whip, shield, name):
    with tempfile.TemporaryDirectory() as folder:
        input_path, log_path = os.path.join(folder, 'input.txt'), os.path.join(folder, 'log')
        lines, last = ['60 START', '70 -', '200 START', '210 -'], None
        for i, b in enumerate(buttons):
            if b != last:
                lines.append(f'{START + 40 + i} {names_of(b)}')
                last = b
        with open(input_path, 'w') as f:
            f.write('\n'.join(lines) + '\n')
        # An empty list of who is there, and a clock that stands still. These addresses hold FF.
        nobody = 0xCAB6 if 'europe' in args.rom.lower() else 0xCB03
        pokes = [(300, 99999, 0x3D, nobody & 255), (300, 99999, 0x3E, nobody >> 8), (300, 99999, 0x84, 0),
                 (300, 99999, 0x434, whip), (300, 99999, 0x4F, shield)]
        if place != '0.0.0':
            kind, area, section = (int(p) for p in place.split('.'))
            pokes += [(START + 30, START + 30, at, v) for at, v in ((0x30, kind), (0x50, area), (0x51, section), (0x2C, 8))]
        command = [os.path.abspath(args.play), args.rom, '--input', input_path, '--frames', str(START + 40 + len(buttons)), '--log', log_path]
        for a, b, at, v in pokes:
            command += ['--poke', str(a), str(b), f'{at:X}', f'{v:X}']
        subprocess.run(command, check=True, stdout=subprocess.DEVNULL)
        with open(log_path, 'rb') as f:
            log = f.read()
    frames = len(log) // FRAME
    ram = lambda f: log[f * FRAME:f * FRAME + RAM]
    first = next(f for f in range(300, frames) if ram(f)[0x18] == 5 and ram(f)[0x2C] == 2) + 1
    # The original sometimes needs longer than a picture for a step.
    stepped = [f for f in range(first, frames) if ram(f)[0x1D] != ram(f - 1)[0x1D]]
    feed = bytearray()
    for f in stepped:
        jump = place != '0.0.0' and f == START + 30
        feed += bytes([ram(f)[0xF7], ram(f)[0x1D], int(jump)]) + (bytes(int(p) for p in place.split('.')) if jump else bytes(3)) + bytes([whip, shield])
    done = subprocess.run([os.path.abspath(args.sim), args.rom], input=bytes(feed), stdout=subprocess.PIPE, check=True).stdout
    seen, pictures, wrong_pictures, known, worst, most, steps = set(), 0, 0, 0, None, 0, 0
    for i, f in enumerate(stepped[:-1]):
        r = ram(stepped[i + 1] - 1)  # when the step is done
        if r[0x18] == 7 or r[0x2C] == 9:
            break  # the game is over, or he went into a house, which the new game can't do yet
        steps += 1
        new = dict(zip(NAMES, struct.unpack_from(STATE, done, i * STEP)))
        old = original_state(r)
        seen.add((new['state'], new['kind'], new['area'], new['section']))
        skip = {'mode', 'dark', 'dying', 'flash'}
        if r[0x18] == 5 and MODES[r[0x2C]] != new['mode']:
            print(f'{name}: DIFFERENT at picture {f}, step {i}: the original is in part {r[0x2C]}, the new game in {new["mode"]}')
            return False, seen
        if new['dying']:
            skip.add('state')
        # Where a part of the whip was, once it is gone, doesn't matter.
        for part in ('whip', 'whip_end'):
            if not old[part] and not new[part]:
                skip |= {part + '_x', part + '_y'}
        wrong = [k for k in NAMES if k not in skip and new[k] != old[k]]
        if wrong:
            print(f'{name}: DIFFERENT at picture {f}, step {i}, {old["kind"]}.{old["area"]}.{old["section"]}, state {old["state"]}: '
                  + ', '.join(f'{k} {old[k]} is {new[k]}' for k in wrong))
            if args.all:
                for j in range(max(i - 12, 0), i + 1):
                    r, n = ram(stepped[j + 1] - 1), dict(zip(NAMES, struct.unpack_from(STATE, done, j * STEP)))
                    o = original_state(r)
                    print(f'  step {j}: buttons {names_of(r[0xF7])}, part {r[0x2C]}; ' + ', '.join(f'{k} {o[k]}' + ('' if o[k] == n[k] else f' ({n[k]})') for k in o))
            return False, seen
        # What a step did is seen two pictures later in the original.
        if i + 2 < len(stepped) and new['mode'] == 0 and not new['dark'] and stepped[i + 2] == f + 2 and ram(f + 2)[0x2C] == 3 and not ram(f + 2)[0x21]:
            a = log[(f + 2) * FRAME + PICTURE:(f + 3) * FRAME]
            b = done[i * STEP + 40:(i + 1) * STEP]
            # The original's colors come a picture before the rest, so the swamp starts and stops
            # flashing a picture earlier. And falling into a pit makes a splash there.
            early = (log[f_colors(f + 2) + 1:f_colors(f + 2) + 16:4] == bytes([0x15] * 4)) != bool(new['flash'])
            # The new game has no limit of eight sprites on a line.
            if early or new['dying'] or crowded(log[f_colors(f + 2) - 2048 - 256:f_colors(f + 2) - 2048]):
                known += 1
                continue
            pictures += 1
            a, b = (bytes(FIRST_LINE * WIDTH) + p[FIRST_LINE * WIDTH:END_LINE * WIDTH] + bytes((HEIGHT - END_LINE) * WIDTH) for p in (a, b))
            if a != b:
                wrong_pictures += 1
                dots = [d for d in range(len(a)) if a[d] != b[d]]
                if args.all:
                    print(f'  picture {f + 2}, step {i}, {old["kind"]}.{old["area"]}.{old["section"]}, state {old["state"]}: {len(dots)} dots, lines {dots[0] // WIDTH} to {dots[-1] // WIDTH}')
                if len(dots) > most:
                    most = len(dots)
                    worst = f'picture {f + 2}, step {i}, {old["kind"]}.{old["area"]}.{old["section"]}: {len(dots)} dots, lines {dots[0] // WIDTH} to {dots[-1] // WIDTH}'
                    worst_pictures = [a, b, bytes(0x0F if p == q else 0x16 for p, q in zip(a, b))]
    if worst and args.pictures:
        save_picture(os.path.join(args.pictures, name.replace(' ', '-') + '.png'), worst_pictures)
    print(f'{name}: {steps} steps the same, {pictures - wrong_pictures} of {pictures} pictures, {known} left out' + (f'; most different: {worst}' if worst else ''))
    return True, seen


def main():
    parser = argparse.ArgumentParser()
    for a in ('play', 'sim', 'rom'):
        parser.add_argument(a)
    parser.add_argument('--walks', type=int, default=11)
    parser.add_argument('--seed', type=int, default=1)
    parser.add_argument('--steps', type=int, default=3000)
    parser.add_argument('--at', action='append')
    parser.add_argument('--pictures')
    parser.add_argument('--all', action='store_true', help='list each picture that differs')
    args = parser.parse_args()
    if args.pictures:
        os.makedirs(args.pictures, exist_ok=True)
    good, seen = 0, set()
    for i in range(args.walks):
        place = (args.at or PLACES)[i % len(args.at or PLACES)]
        # Each whip in turn, and every other time the shield, which he carries before him.
        whip, shield = i % 5, i % 2
        ok, what = run(args, place, walk(random.Random(args.seed + i), args.steps), whip, shield, f'walk {args.seed + i} from {place}')
        good += ok
        seen |= what
    print(f'{good} of {args.walks} walks the same; states seen {sorted({s[0] for s in seen})}, sections {len({s[1:] for s in seen})}')
    sys.exit(good != args.walks)


main()
