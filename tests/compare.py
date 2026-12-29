"""Plays the original and the new game with the same buttons and compares each step of them.

usage: compare.py PLAY SIM ROM [--walks N] [--seed S] [--steps N] [--at KIND.AREA.SECTION] [--pictures FOLDER]

PLAY and SIM are build/play and build/sim. Each walk presses buttons at random, in a way that gets
somewhere. People and enemies the new game doesn't have yet are kept away from the original.
Prints the first difference of each walk's steps, how many of its
pictures are the same, and with --pictures saves the most different one of each walk.
"""
import argparse, os, random, struct, subprocess, sys, tempfile

RAM, FRAME = 2048, 2048 + 256 + 2048 + 32 + 61440
PICTURE = FRAME - 61440
WIDTH, HEIGHT = 256, 240
STATE = '<BBBBBBHBHBBBBBhhBBBBBBBBBBBBBHBHBBBBBBBBBBBBBBBBBBBBBBBB'
NAMES = ('mode dark dying kind area section view_x view_x_part view_y view_y_part x x_part y y_part speed_x speed_y state figure right '
         'whip whip_x whip_y whip_end whip_end_x whip_end_y health lives flash '
         'health_most hearts level experience night day hour minute minute_wait safe blink box laurels garlic weapons relics things wields voice0 voice1 voice2 voice3 voice4 voice5 weapon relic in_weapons broken').split()
ACTORS, THROWN, ACTORS_AT, HEAD = 12, 3, 64, 384
ACTOR = '<BBBBBBBBhhBBBBBB'
ACTOR_NAMES = 'type place state away x x_part y y_part speed_x speed_y right figure blink health hurt step'.split()
STEP = HEAD + WIDTH * HEIGHT
FRONT, FRONT_AT = '<BBBHBBB16s', 360
FRONT_NAMES = 'part at chosen x place sign wait typed'.split()
COMES, TITLE, MENU, ENTER, STARTS, OVER, SHOWS_PASSWORD, WON, ENDS = range(1, 10)  # the parts of the title and the like
PUT_AFTER = 150  # pictures after START until --put
WEAK_AFTER = 1700  # and until --weak
FRONT_LEAD = 120  # pictures until the title takes buttons
PLAYS, LEVEL, TALK = 0, 10, 11
MODES = {8: 1, 10: 2, 2: 3, 0: 4, 1: 4, 3: PLAYS, 4: 6, 5: 7, 6: 8, 7: 9, 9: 12, 11: 12, 12: 13}
SHAKES, STATUS, PAUSE = 13, 14, 15
SHOWS = (0, 6, 7, 9, 10, 11, 13, 14, 15)  # in these modes the scene can be seen
LISTS = 0x8192  # bank 1: who lives where, by kind, area and section
# The original has bits of other rows, or their colors, at the very top and bottom, outside of
# these lines.
FIRST_LINE, END_LINE = 13, 229
FIRST_HOUSE, FIRST_MANSION = 7, 6
VOICES = {f'voice{i}' for i in range(6)}
GOODS = ('wields', 'laurels', 'garlic', 'weapons', 'relics', 'things')
START = 480  # the picture by which the first town can be seen

# Outdoors, by kind and area: the first town and the ways that lead out of it, and a few more
# for the kinds of ground they have.
PLACES = ['0.0.0', '0.0.128', '2.0.0', '2.0.1', '2.0.2', '2.0.3', '2.0.131', '2.7.128', '2.7.1', '2.7.2', '2.7.130']


def f_colors(frame):
    return frame * FRAME + PICTURE - 32


def explained(sprites, dots):
    """The dots that differ for a known reason. The console leaves some sprites out where more than
    eight are on a line, and the original changes in each picture which of two is in front. The new
    game shows all, always in the same order."""
    on = [[] for _ in range(HEIGHT)]
    for i in range(0, 256, 4):
        for y in range(sprites[i] + 1, min(sprites[i] + 17, HEIGHT)):
            on[y].append(sprites[i + 3])
    return {d for d in dots if len(on[d // WIDTH]) > 8 or sum(x <= d % WIDTH < x + 8 for x in on[d // WIDTH]) > 1}


def signed(v):
    return v - 65536 if v & 0x8000 else v


def decimal(v):
    return (v >> 4) * 10 + (v & 15)


def original_actor(r, i):
    i = i + 6 if i < ACTORS else i - ACTORS + 3  # his weapons come before them
    return dict(type=r[0x3B4 + i], place=r[0x432 + i], state=r[0x3D8 + i], away=r[0x3C6 + i] & (0xEF if r[0x2C] == 3 and r[0x3F] != 0xFF and not r[0x26] else 0xEB), x=r[0x348 + i], x_part=r[0x35A + i],
                y=r[0x324 + i], y_part=r[0x336 + i], speed_x=signed(r[0x390 + i] << 8 | r[0x3A2 + i]), speed_y=signed(r[0x36C + i] << 8 | r[0x37E + i]),
                right=int(r[0x420 + i] != 0), figure=r[0x300 + i], blink=r[0x312 + i], health=r[0x4C2 + i], hurt=r[0x4F8 + i], step=r[0x444 + i])


def original_front(r):
    """The title and the like from the original's memory, or None while he plays."""
    part, at, enters = r[0x18], r[0x19], r[0x4EF]
    if part in (5, 6):  # he plays, or died
        return None
    if part == 8 and at >= 5:
        found = dict(part=ENTER, at=enters)
    elif part == 11:
        found = dict(part=SHOWS_PASSWORD, at={0: 0, 1: enters - 5, 2: 6}[at])
    else:
        found = dict(part={0: COMES, 1: TITLE, 8: MENU, 15: STARTS, 4: STARTS, 7: OVER, 12: WON, 13: WON, 9: WON, 10: ENDS, 14: ENDS}.get(part, -part), at={12: 0, 13: 1, 9: 2, 10: r[0x47A], 14: 8}.get(part, 0 if part in (4, 15) else at))
    if found['part'] == TITLE:
        found |= dict(x=(r[0xFF] & 1) << 8 | r[0xFD])
    if found['part'] == OVER or found['part'] == MENU and at == 4:
        found |= dict(chosen=r[0x23])
    if found['part'] == ENTER and enters >= 2:
        found |= dict(place=r[0x4F1], sign=r[0x4F4], typed=bytes(r[0x540:0x540 + r[0x4F1]]))  # behind it is what was there before
    if found['part'] == SHOWS_PASSWORD and at == 1 and enters > 6:
        found |= dict(typed=bytes(r[0x530:0x540]))
    return found


def password(prg, europe, things, row, added):
    """The signs of a password for seven bytes: level, day, laurels and garlic, relics, things, weapons, whip."""
    byte = lambda a: prg[0x10000 + (a & 0x3FFF)]
    at = (0xB21A if europe else 0xB228) + row * 2
    at = byte(at) | byte(at + 1) << 8
    all_of_it = 0
    for b in things + [sum(things) >> 8, sum(things) & 255, added << 4 | row]:
        all_of_it = all_of_it << 8 | b
    signs = [all_of_it >> 75 - 5 * i & 31 for i in range(16)]
    return [(v ^ byte(at + i)) + added if i < 14 else v for i, v in enumerate(signs)]


def front_buttons(rng, prg, europe, steps):
    """From the title to a new game, or to a password: a right one, one with a wrong sign, or anything."""
    right, left, down, up, start, select, whip, jump = (1 << i for i in range(8))
    out = [0] * FRONT_LEAD
    for _ in range(rng.randint(0, 3)):  # look at the title
        out += [0] * rng.choice([20, 90, 300, 700]) + [rng.choice([select, start | select, jump])] + [0]
    out += [0] * rng.randint(1, 200) + [start] + [0] * rng.randint(20, 60)
    presses = rng.randint(0, 5)
    for _ in range(presses):
        out += [select] * rng.randint(1, 9) + [0] * rng.randint(1, 9)
    out += [start, 0]
    if presses % 2 == 0:
        return out + [0] * 460 + with_pauses(rng, walk(rng, steps, True))
    out += [0] * 40
    things = [rng.randrange(7), rng.randrange(10) << 4 | rng.randrange(10), rng.randrange(9) << 4 | rng.randrange(9), rng.randrange(128), rng.randrange(16), rng.randrange(128), rng.randrange(5)]
    signs = password(prg, europe, things, rng.randrange(16), rng.randrange(8))
    kind = rng.randrange(4)
    if kind == 1:
        signs[rng.randrange(16)] = rng.randrange(36)
    place = 0  # where the cursor is

    def go(to):
        """The cursor moves once in eight steps while a button is held."""
        nonlocal place, out
        while place != to:
            row, col, to_row, to_col = place // 10, place % 10, to // 10, to % 10
            if row != to_row and not (col == 9 and to_row == 3):
                out += [down if to_row > row else up] * 8 + [0]
                place += 10 if to_row > row else -10
            else:
                out += [right if to_col > col else left] * 8 + [0]
                place += 1 if to_col > col else -1
            while len(out) % 8:  # so that each press meets just one of those steps
                out.append(0)

    while len(out) % 8:
        out.append(0)
    if kind == 2:
        for _ in range(60):
            out += [rng.choice([right, left, down, up, whip, jump, jump])] * rng.randint(1, 20) + [0] * rng.randint(1, 5)
        return out + [0] * 200
    for i, sign in enumerate(signs):
        go(sign)
        out += [jump, 0] + [0] * 6
        if kind == 3 and i < 15 and rng.random() < 0.4:  # take it back and type it again
            out += [whip, 0] + [0] * 6 + [jump, 0] + [0] * 6
            if rng.random() < 0.5:  # and go back and forth
                for arrow in 36, 37:
                    go(arrow)
                    out += [jump, 0] + [0] * 6
    go(38)
    return out + [jump, 0] + [0] * 460 + with_pauses(rng, walk(rng, steps, True))


def unknown_ones(prg, known):
    """Changes to the ROM that put all others where nobody ever comes."""
    byte = lambda a: prg[0x4000 + (a & 0x3FFF)]
    word = lambda a: byte(a) | byte(a + 1) << 8

    def table(at):
        """The addresses in a table that ends where the first of them points."""
        found, end = [], 0xFFFF
        while at < end and 0x8000 <= word(at) < 0xC000:
            found.append(word(at))
            if word(at) > at:
                end = min(end, word(at))
            at += 2
        return found

    lines = set()
    for areas in table(LISTS)[:6]:
        for sections in table(areas):
            for who in table(sections):
                while byte(who) != 0xFF and who < 0xBFFC:
                    if byte(who + 2) not in known:
                        lines.add(f'1 {who + 1:X} FE')
                    who += 4
    return sorted(lines)


def someone(prg, place, who):
    """Changes to the ROM that make someone else of the first one in a place: TYPE:WHAT, both hexadecimal."""
    byte = lambda a: prg[0x4000 + (a & 0x3FFF)]
    at = LISTS
    for i in place.split('.'):
        at += int(i) * 2
        at = byte(at) | byte(at + 1) << 8
    return [f'1 {at + 2 + i:X} {v}' for i, v in enumerate(who.split(':'))]


def original_state(r):
    """The same facts from the original's memory."""
    word = lambda high, low: r[high] << 8 | r[low]
    s = dict(kind=r[0x30], area=r[0x50], section=r[0x51], view_x=word(0x54, 0x53), view_x_part=r[0x52], view_y=r[0x57] * 224 + r[0x56],
             view_y_part=r[0x55], x=r[0x348], x_part=r[0x35A], y=r[0x324], y_part=r[0x336], speed_x=signed(word(0x6D, 0x6C)),
             speed_y=signed(word(0x36C, 0x37E)), state=r[0x3D8], figure=r[0x300], right=int(r[0x420] != 0), whip=r[0x301], whip_x=r[0x349],
             whip_y=r[0x325], whip_end=r[0x302], whip_end_x=r[0x34A], whip_end_y=r[0x326], health=r[0x80], lives=r[0x31], health_most=r[0x81],
             hearts=decimal(r[0x49]) * 100 + decimal(r[0x48]), level=r[0x8B], experience=decimal(r[0x47]) * 100 + decimal(r[0x46]),
             night=r[0x82], day=decimal(r[0x83]), hour=decimal(r[0x86]), minute=decimal(r[0x85]), minute_wait=r[0x84], safe=r[0x4F8], blink=r[0x312], box=r[0x7A], laurels=r[0x4C], garlic=r[0x4D], weapons=r[0x4A], relics=r[0x91], things=r[0x92], wields=r[0x434], weapon=r[0x90], relic=r[0x4F], in_weapons=r[0x33])
    return s


def walk(rng, steps, town=False):
    """Buttons for so many pictures: runs in one direction for a while, with jumps, whips and stairs."""
    right, left, down, up, whip, jump = 1, 2, 4, 8, 64, 128
    out, way = [], rng.choice([right, left])
    while len(out) < steps:
        what = rng.random()
        if town and rng.random() < 0.3:  # doors, talk and trade
            out += rng.choice([[up] * 3, [whip, 0] * 3, [whip], [0] * 300 + [whip], [0] * 40 + [way] + [0] * 5 + [whip]]) + [0] * rng.randint(1, 12)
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


def with_pauses(rng, buttons):
    """Throws, and puts pauses in, with something chosen in most of them."""
    buttons, throws = list(buttons), False
    for i, b in enumerate(buttons):
        if b & 64:
            throws = throws if i and buttons[i - 1] & 64 else rng.random() < 0.6
            buttons[i] = (b | 8) & ~4 if throws else b
    for _ in range(len(buttons) // 60):
        at = rng.randrange(len(buttons) - 4)
        buttons[at:at + 4] = [buttons[at] & 3, 72 | buttons[at] & 3, 72, 0]
    right, left, down, up, start, select = 1, 2, 4, 8, 16, 32
    out, at = [], 0
    while at < len(buttons):
        now = rng.randint(20, 400)
        out += buttons[at:at + now]
        at += now
        if rng.random() < 0.3:
            out += [0, select] + [rng.choice([0, right, start])] * rng.randint(1, 30) + [0, select, 0]
            continue
        out += [0, start] + [0] * rng.randint(0, 40)
        for _ in range(rng.randint(0, 8)):
            out += [rng.choice([right, right, left, down, up])] * rng.randint(1, 6) + [0] * rng.randint(1, 12)
        out += [start, 0] if rng.random() < 0.9 else [0]
    return out[:len(buttons)]


def trades(rng, steps):
    """Walks up and down, and talks and buys wherever someone is."""
    right, left, whip = 1, 2, 64
    out = [right] * rng.randint(60, 200)
    while len(out) < steps:
        out += [rng.choice([0, 0, 0, right, left])] * rng.randint(1, 40) + [whip] + [0] * rng.randint(1, 30)
        if rng.random() < 0.3:
            out += [0] * rng.randint(250, 500)
        if rng.random() < 0.6:
            out += [rng.choice([left, right]), 0] * rng.randint(0, 2) + [whip] + [0] * rng.randint(1, 90)
    return out[:steps]


def special(rng, steps, what):
    """Kneels until a hidden way or the whirlwind comes, goes to the ferry and stays on it for long, or fights."""
    right, left, down, up, whip, jump = 1, 2, 4, 8, 64, 128
    if what == 'fight':
        out = []
        while len(out) < steps:
            way = rng.choice([right, left])
            out += [way | rng.choice([0, jump])] * rng.randint(1, 25) + [0] * rng.randint(0, 6)
            out += ([jump] * rng.randint(4, 14) if rng.random() < 0.5 else []) + [whip | rng.choice([0, 0, down, up])] + [0] * rng.randint(4, 24)
        return out[:steps]
    if what == 'kneel':
        out = [0] * 120 + [rng.choice([right, left, 0])] * rng.randint(0, 25) + [down] * rng.randint(290, 420)
        return (out + rng.choice([[0] * 900, []]) + walk(rng, steps))[:steps]
    way, out = rng.choice([right, right, left]), []
    while len(out) < steps * 2 // 3:
        out += [way] * rng.randint(4, 40) + [whip] + [0] * rng.randint(1, 8) + [whip, 0] * rng.randint(0, 2)
        if rng.random() < 0.4:
            out += [0] * 250 + [whip] + [0] * rng.randint(20, 60)
        if rng.random() < 0.4:
            out += [way | jump] * rng.randint(5, 30) + [0] * rng.randint(30, 300)
    return (out + walk(rng, steps))[:steps]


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


def run(args, place, buttons, whip, shield, time, level, name, who=None, title=False, last_life=False):
    with tempfile.TemporaryDirectory() as folder:
        input_path, log_path = os.path.join(folder, 'input.txt'), os.path.join(folder, 'log')
        lines, last = [] if title else ['60 START', '70 -', '200 START', '210 -'], None
        for i, b in enumerate(buttons):
            if b != last:
                lines.append(f'{i + 1 if title else START + 40 + i} {names_of(b)}')
                last = b
        with open(input_path, 'w') as f:
            f.write('\n'.join(lines) + '\n')
        patch_path = os.path.join(folder, 'patch.txt')
        patch = args.patch + (someone(args.prg, place, who) if who else [])
        with open(patch_path, 'w') as f:
            f.write('\n'.join(patch) + '\n')
        kind, area, section = (int(p) for p in place.split('.'))
        night, hour, minute = time
        hearts = 50 + 50 * (level % 5)
        relics, things, health = (0, 0x20, 0x40, 0x60)[level % 4], level % 2, 48 - 6 * level if args.trade else 48
        weapons, laurels, garlic, weapon = 0, 0, 0, 0
        if args.pauses:
            relics, things, weapons, laurels, garlic = (level * 73 + 31) & 0x7F, (level * 5 + 15) & 15, (level * 37 + 127) & 0x7F, level % 4 + 1, level % 3 + 1
            weapon = int(name.split()[1]) % 10 if args.weapon is None else args.weapon
        experience = 99 + 50 * level  # two more points and he reaches the next level
        bcd = lambda v: v // 10 * 16 + v % 10
        pokes = [(300, START + 30, 0x434, whip), (300, START + 30, 0x4F, shield)]
        pokes += [(START + 30, START + 30, at, v) for at, v in ((0x30, kind), (0x50, area), (0x51, section), (0x2C, 8), (0x82, night),
                                                                (0x86, bcd(hour)), (0x85, bcd(minute)), (0x8B, level),
                                                                (0x47, bcd(experience // 100)), (0x46, bcd(experience % 100)), (0x48, bcd(hearts % 100)),
                                                                (0x49, bcd(hearts // 100)), (0x91, relics), (0x92, things), (0x80, health), (0x4A, weapons), (0x4C, laurels), (0x4D, garlic), (0x90, weapon))]
        mansion = kind == 1 and area >= FIRST_MANSION and section == 0
        house = kind == 0 and area >= FIRST_HOUSE and section == 0
        if mansion:  # through its door
            pokes = [p for p in pokes if p[2] not in (0x2C, 0x51)]
            pokes += [(START + 30, START + 30, at, v) for at, v in ((0x2C, 11), (0x8F, 0x80), (0x51, 0), (0x458, 0), (0x46A, 0), (0x47C, 0), (0x48E, 0),
                                                                    (0x4A0, 0x40), (0x4B2, 0xBD), (0x4E, area - FIRST_MANSION))]
        if house:  # through its door, from a place in the first town
            pokes = [p for p in pokes if p[2] not in (0x2C, 0x51)]
            pokes += [(START + 30, START + 30, at, v) for at, v in ((0x2C, 9), (0x8F, 0), (0x51, 0), (0x458, 0), (0x46A, 0), (0x47C, 18), (0x48E, 1),
                                                                    (0x4A0, 0x40), (0x4B2, 171), (0x4E, 0))]
        lives = 3
        if last_life:
            lives, health = 1, 4
            pokes = [(a, b, at, health if at == 0x80 else v) for a, b, at, v in pokes] + [(START + 30, START + 30, 0x31, lives)]
        if title:
            pokes = []
        put = [int(v) for v in args.put.split(',')] if args.put else (0, 0)
        if args.put:
            pokes += [(START + PUT_AFTER, START + PUT_AFTER, 0x348, put[0]), (START + PUT_AFTER, START + PUT_AFTER, 0x324, put[1])]
        if kind == 5 and not title:
            pokes += [(START + 30, START + 30, 0x56, 0), (START + 30, START + 30, 0x57, 0)]
        if args.day:
            pokes += [(START + 30, START + 30, 0x83, bcd(args.day))]
        if args.weak:
            pokes += [(START + WEAK_AFTER, START + WEAK_AFTER, 0x4C8, args.weak)]
        command = [os.path.abspath(args.play), args.rom, '--input', input_path, '--frames', str(START + 40 + len(buttons)), '--log', log_path, '--patch', patch_path]
        for a, b, at, v in pokes:
            command += ['--poke', str(a), str(b), f'{at:X}', f'{v:X}']
        subprocess.run(command, check=True, stdout=subprocess.DEVNULL)
        with open(log_path, 'rb') as f:
            log = f.read()
    frames = len(log) // FRAME
    ram = lambda f: log[f * FRAME:f * FRAME + RAM]
    first = next(f for f in range(1 if title else 300, frames) if (ram(f)[0x1D] if title else ram(f)[0x18] == 5 and ram(f)[0x2C] == 2)) + (not title)
    # The original sometimes needs longer than a picture for a step.
    stepped = [f for f in range(first, frames) if ram(f)[0x1D] != ram(f - 1)[0x1D]]
    feed = bytearray()
    for f, after in zip(stepped, stepped[1:] + [frames]):
        jump = f == START + 30 and not title
        pressed, at = ram(f)[0xF7], f - START - 40
        if (ram(f)[0x4ED] or ram(f - 1)[0x4ED]) and 0 <= at < len(buttons):
            pressed = buttons[at]  # the original has its own there
        feed += bytes([pressed, ram(f)[0x1D], ram(f - 1)[0x2E], 3 if title and f == first else int(jump) * (1 + (house or mansion)), kind, area, section, whip, shield, night, hour, minute, level, experience & 255, experience >> 8, hearts, relics, things, health, ram(after - 1)[0xA9], weapons, laurels, garlic, weapon, lives, *(put if f == START + PUT_AFTER else (0, 0)), args.weak if f == START + WEAK_AFTER else 0, args.day or 0])
    done = subprocess.run([os.path.abspath(args.sim), args.rom] + (' '.join(someone(args.prg, place, who)).split() if who else []), input=bytes(feed), stdout=subprocess.PIPE, check=True).stdout
    thrown, fronts, front_pictures, front_wrong, cards, wrong_cards = set(), set(), 0, 0, 0, 0
    seen, types, pictures, order, wrong_pictures, known, worst, most, steps = set(), set(), 0, 0, 0, 0, None, 0, 0
    apart, unheard, sounds = [0] * 6, [], set()
    new, in_mode, talks, bought = {'mode': None}, 0, 0, []
    for i, f in enumerate(stepped[:-1]):
        r = ram(stepped[i + 1] - 1)  # when the step is done
        steps += 1
        last_mode = new['mode']
        new = dict(zip(NAMES, struct.unpack_from(STATE, done, i * STEP)))
        front, new_front = original_front(r), dict(zip(FRONT_NAMES, struct.unpack_from(FRONT, done, i * STEP + FRONT_AT)))
        if front or new_front['part']:
            front = front or {'part': 0}
            wrong = [k for k in front if front[k] != (new_front[k][:len(front[k])] if k == 'typed' else new_front[k])]
            if wrong:
                print(f'{name}: DIFFERENT at picture {f}, step {i}, in the title or the like: ' + ', '.join(f'{k} {front[k]} is {new_front[k]}' for k in wrong) + f'; {new_front}')
                return False, seen
            fronts.add((front['part'], front['at']))
            lead = 1 if front['part'] == TITLE else 2  # the scroll comes a picture before the cursors
            quiet = ram(f + lead)[0x21] if f + lead < frames else 1
            quiet |= front['part'] == TITLE and r[0x19] == 0 and r[0x2A] == 0xB3  # it writes the text again, and the picture jumps once
            if i + 3 < len(stepped) and stepped[i + 3] == f + 3 and not quiet and front == original_front(ram(stepped[i + 2] - 1)) | {k: front[k] for k in ('x',) if k in front}:
                at = f + lead
                a, b = log[at * FRAME + PICTURE:(at + 1) * FRAME], done[i * STEP + HEAD:(i + 1) * STEP]
                front_pictures += 1
                if front['part'] in (WON, ENDS):  # what it writes comes a picture before the figures
                    early = log[(at - 1) * FRAME + PICTURE:at * FRAME]
                    a = bytes(q if q == p else r for p, q, r in zip(b, early, a))
                    fine = explained(log[f_colors(at) - 2048 - 256:f_colors(at) - 2048], [d for d in range(len(a)) if a[d] != b[d]])
                    a = bytes(q if d in fine else p for d, (p, q) in enumerate(zip(a, b)))
                if a != b:
                    front_wrong += 1
                    dots = [d for d in range(len(a)) if a[d] != b[d]]
                    if args.all:
                        print(f'  picture {at}, step {i}, {front}: {len(dots)} dots, lines {dots[0] // WIDTH} to {dots[-1] // WIDTH}')
                    if len(dots) > most:
                        most = len(dots)
                        worst = f'picture {at}, step {i}, {front}: {len(dots)} dots, lines {dots[0] // WIDTH} to {dots[-1] // WIDTH}'
                        worst_pictures = [a, b, bytes(0x0F if p == q else 0x16 for p, q in zip(a, b))]
            had = new
            continue
        in_mode = in_mode + 1 if new['mode'] == last_mode else 0
        old = original_state(r)
        if last_mode is not None and any(new[k] != had[k] for k in GOODS):
            bought.append(', '.join(f'{k} {new[k]}' for k in GOODS if new[k] != had[k]))
        had = new
        talks += in_mode == 0 and new['mode'] == TALK
        seen.add((new['mode'], new['state'], new['kind'], new['area'], new['section']))
        skip = VOICES | {'broken', 'mode', 'dark', 'dying', 'flash'} | (set() if new['mode'] in (6, TALK, STATUS) else {'box'})
        mode = MODES.get(r[0x2C])
        if r[0x26]:
            mode = STATUS if r[0x26] == 1 else PAUSE
        elif mode == PLAYS and r[0x3F] == 0xFF:
            mode = LEVEL if r[0x40] >> 5 == 7 else TALK
        if r[0x18] == 5 and mode != new['mode']:
            print(f'{name}: DIFFERENT at picture {f}, step {i}: the original is in part {r[0x2C]}, the new game in {new["mode"]}')
            return False, seen
        # The sounds, where one is on for long enough that a step more or less doesn't matter.
        heard = [r[0xB1 + j] for j in range(6)], [new[f'voice{j}'] for j in range(6)]
        for j in range(6):
            apart[j] = apart[j] + 1 if heard[0][j] != heard[1][j] else 0
            if apart[j] == 6 and new['mode'] != 3:
                unheard.append(f'step {i}, {new["mode"]}, channel {j}: {heard[0][j]:02X} is {heard[1][j]:02X}')
            sounds.add(heard[1][j])
        if new['dying']:
            skip.add('state')
        # Where a part of the whip was, once it is gone, doesn't matter.
        for part in ('whip', 'whip_end'):
            if not old[part] and not new[part]:
                skip |= {part + '_x', part + '_y'}
        for j in range(ACTORS + THROWN):
            a, b = original_actor(r, j), dict(zip(ACTOR_NAMES, struct.unpack_from(ACTOR, done, i * STEP + ACTORS_AT + j * 18)))
            b['away'] &= 0xEF if r[0x2C] == 3 and r[0x3F] != 0xFF and not r[0x26] else 0xEB  # the text hides them all
            if not a['type'] and (not b['type'] or new['mode'] == 3):  # it clears them while it loads the room
                continue
            (types if j < ACTORS else thrown).add(b['type'])
            old |= {f'{k}#{j}': v for k, v in a.items()}
            new |= {f'{k}#{j}': v for k, v in b.items()}
        wrong = [k for k in new if k not in skip and new[k] != old.get(k)]
        if wrong:
            print(f'{name}: DIFFERENT at picture {f}, step {i}, {old["kind"]}.{old["area"]}.{old["section"]}, state {old["state"]}: '
                  + ', '.join(f'{k} {old.get(k)} is {new[k]}' for k in wrong)
                  + '; types ' + ', '.join(f'#{k[5:]} {v:02X}' for k, v in new.items() if k.startswith('type#') and v))
            if args.all:
                for j in range(max(i - 12, 0), i + 1):
                    r, n = ram(stepped[j + 1] - 1), dict(zip(NAMES, struct.unpack_from(STATE, done, j * STEP)))
                    o = original_state(r)
                    print(f'  step {j}: buttons {names_of(r[0xF7])}, part {r[0x2C]}; ' + ', '.join(f'{k} {o[k]}' + ('' if o[k] == n[k] else f' ({n[k]})') for k in o))
                    for k in range(ACTORS):
                        if r[0x3BA + k]:
                            print(f'    #{k} ' + ', '.join(f'{x} {y}' for x, y in original_actor(r, k).items()))
            return False, seen
        # What a step did is seen two pictures later in the original, but the scene's tiles and
        # colors already one picture later. While play stops for the night, only those change.
        late = 1 if new['mode'] in (6, 7, 9, TALK, SHAKES, STATUS, PAUSE) else 2
        if new['mode'] == 4 and in_mode > 8 and i + 3 < len(stepped) and ram(f + 3)[0x2C] == 1:  # how many lives he has left
            cards += 1
            wrong_cards += log[(f + 2) * FRAME + PICTURE:(f + 3) * FRAME] != done[i * STEP + HEAD:(i + 1) * STEP]
        if i + late < len(stepped) and new['mode'] in SHOWS and not new['dark'] and stepped[i + late] == f + late and MODES.get(ram(f + late)[0x2C]) in SHOWS and not ram(f + late)[0x21]:
            a = log[(f + late) * FRAME + PICTURE:(f + late + 1) * FRAME]
            b = done[i * STEP + HEAD:(i + 1) * STEP]
            # The original's colors come a picture before the rest, so the swamp starts and stops
            # flashing a picture earlier. The text or a pause comes over the last step of play, and its first steps also hide the sprites.
            early = late == 2 and (ram(f + late)[0x2C] == 4 or ram(f + late)[0x3F] == 0xFF or ram(f + late)[0x26]) or late == 1 and in_mode < 2 + (r[0x40] >> 5 == 2) or (log[f_colors(f + late) + 1:f_colors(f + late) + 16:4] == bytes([0x15] * 4)) != bool(new['flash'])
            # A block that breaks is gone a picture earlier as well.
            if early or late == 2 and i + 1 < len(stepped) - 1 and dict(zip(NAMES, struct.unpack_from(STATE, done, (i + 1) * STEP)))['broken'] > new['broken']:
                known += 1
                continue
            pictures += 1
            a, b = (bytes(FIRST_LINE * WIDTH) + p[FIRST_LINE * WIDTH:END_LINE * WIDTH] + bytes((HEIGHT - END_LINE) * WIDTH) for p in (a, b))
            dots = [d for d in range(len(a)) if a[d] != b[d]] if a != b else []
            if dots:
                sprites = log[f_colors(f + late) - 2048 - 256:f_colors(f + late) - 2048]
                fine = explained(sprites, dots)
                dots = [d for d in dots if d not in fine]
                order += not dots
            if dots:
                wrong_pictures += 1
                if args.all:
                    print(f'  picture {f + late}, step {i}, mode {new["mode"]}, box {new["box"]} {r[0x7A]}, {old["kind"]}.{old["area"]}.{old["section"]}, state {old["state"]}: {len(dots)} dots, lines {dots[0] // WIDTH} to {dots[-1] // WIDTH}')
                if args.all and len(dots) > 90:
                    print('    sprites', [tuple(sprites[q:q + 4]) for q in range(0, 256, 4) if sprites[q] < 0xEF], 'blinks', [new.get(f'blink#{q}') for q in range(12)], 'clock', r[0x1D])
                if len(dots) > most:
                    most = len(dots)
                    worst = f'picture {f + late}, step {i}, {old["kind"]}.{old["area"]}.{old["section"]}: {len(dots)} dots, lines {dots[0] // WIDTH} to {dots[-1] // WIDTH}'
                    worst_pictures = [a, b, bytes(0x0F if p == q else 0x16 for p, q in zip(a, b))]
    if worst and args.pictures:
        save_picture(os.path.join(args.pictures, name.replace(' ', '-').replace(':', '-') + '.png'), worst_pictures)
    if unheard:
        print(f'{name}: {len(unheard)} SOUNDS DIFFERENT: ' + '; '.join(unheard[:6]))
    print(f'{name}: {steps} steps the same, {pictures - wrong_pictures} of {pictures} pictures ({order} but for sprites the console leaves out or puts behind others), {known} left out; enemies {" ".join(f"{t:02X}" for t in sorted(types - {0}))}' + f'; sounds {" ".join(f"{t:02X}" for t in sorted(sounds - {0}))}' + (f'; threw {sorted(thrown - {0})}' if thrown - {0} else '') + (f'; title and the like {sorted(fronts)}, {front_pictures - front_wrong} of {front_pictures} pictures' if fronts else '') + (f'; lives shown right in {cards - wrong_cards} of {cards} pictures' if cards else '') + (f'; talks {talks}' if talks else '') + (f'; got {"; ".join(bought)}' if bought else '') + (f'; most different: {worst}' if worst else ''))
    return True, seen


def main():
    parser = argparse.ArgumentParser()
    for a in ('play', 'sim', 'rom'):
        parser.add_argument(a)
    parser.add_argument('--walks', type=int, default=11)
    parser.add_argument('--seed', type=int, default=1)
    parser.add_argument('--only', type=int, help='just the walk of this number')
    parser.add_argument('--steps', type=int, default=3000)
    parser.add_argument('--at', action='append')
    parser.add_argument('--pictures')
    parser.add_argument('--relic', type=int, help='the relic in use, 0 to 6')
    parser.add_argument('--who', action='append', help='TYPE:WHAT in place of the first one there, one for each walk')
    parser.add_argument('--pauses', action='store_true', help='with pauses, things to choose and weapons to throw')
    parser.add_argument('--weapon', type=int, help='the one in use at first, 0 to 9, with --pauses')
    parser.add_argument('--title', action='store_true', help='from the title, with passwords')
    parser.add_argument('--last-life', action='store_true', help='with little health and one life, to see the end of the game')
    parser.add_argument('--trade', action='store_true', help='talk and buy rather than walk about')
    parser.add_argument('--put', help='X,Y: where in the view he starts, once he is there')
    parser.add_argument('--weak', type=int, default=0, help='what Dracula has left of his health, once he is there')
    parser.add_argument('--day', type=int, help='the day; the endings differ from the 8th and the 15th')
    parser.add_argument('--special', choices=('kneel', 'ferry', 'fight'), help='kneel for long, speak to the ferryman and go with him, or whip and throw a lot')
    parser.add_argument('--all', action='store_true', help='list each picture that differs')
    args = parser.parse_args()
    if args.pictures:
        os.makedirs(args.pictures, exist_ok=True)
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'reference', 'tools'))
    import rom
    known = {int(t) for t in subprocess.run([os.path.abspath(args.sim), '--known'], stdout=subprocess.PIPE, check=True).stdout.split()}
    args.prg = rom.load(args.rom).prg
    args.patch = unknown_ones(args.prg, known)
    good, seen = 0, set()
    for i in range(args.walks) if args.only is None else [args.only - args.seed]:
        place = (args.at or PLACES)[i % len(args.at or PLACES)]
        # Each whip in turn, and every other time the shield, which he carries before him.
        who = args.who and args.who[i % len(args.who)]
        whip, shield = i % 5, i % 2 if args.relic is None else args.relic
        # By day, by night, and shortly before each ends and begins.
        time = [(0, 12, 0), (1, 20, 0), (0, 17, 20), (1, 5, 20)][i % 4]
        rng = random.Random(args.seed + i)
        buttons = trades(rng, args.steps) if args.trade else walk(rng, args.steps, place[0] == '0')
        if args.special:
            buttons = special(rng, args.steps, args.special)
        if args.pauses:
            buttons = with_pauses(rng, buttons)
        if args.title:
            buttons = front_buttons(rng, args.prg, 'Europe' in args.rom, args.steps)
        if args.last_life:  # at the end he goes on, or looks at his password first
            buttons = [b | (rng.choice([16, 32]) if i % 50 == 49 else 0) for i, b in enumerate(buttons)]
        ok, what = run(args, place, buttons, whip, shield, time, i % 7, f'walk {args.seed + i} from {place}' + (f' with {who}' if who else ''), who, args.title, args.last_life)
        good += ok
        seen |= what
    print(f'{good} of {args.walks} walks the same; modes seen {sorted({s[0] for s in seen})}, states {sorted({s[1] for s in seen})}, sections {len({s[2:] for s in seen})}')
    sys.exit(good != (args.walks if args.only is None else 1))


main()
