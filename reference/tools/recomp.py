"""Translates the original game's code from 6502 to C, from the player's own ROM.

usage: recomp.py ROM_FOLDER OUTPUT_FOLDER [SEEDS_FOLDER]

Writes usa_bank0.c and so on for each release found in the folder, and recompiled.c, which lists
them. The result holds the game's code, so it is never committed. How it works is explained in
docs/development.md.
"""
import pathlib
import sys
from collections import deque

import m6502
import rom as romfile

BANK, FIXED = 0x4000, 7
JUMP_TABLES = {0xC5BB, 0x9E7E}  # A picks one of the addresses that follow the JSR; the second is the music's own
SET_BANK, HOME_BANK, SHOW_BANK = 0xC183, 0xC185, 0xC187  # A is the bank; the second goes back to what the first set
WRITES = {"STA", "STX", "STY"}
CHANGES = {"ASL", "LSR", "ROL", "ROR", "INC", "DEC"}
BRANCHES = {"BPL": "!(c->n & 0x80)", "BMI": "c->n & 0x80", "BVC": "!c->v", "BVS": "c->v", "BCC": "!c->c", "BCS": "c->c", "BNE": "c->z", "BEQ": "!c->z"}
SIMPLE = {
    "TAX": "c->x = set_nz(c, c->a);", "TAY": "c->y = set_nz(c, c->a);", "TXA": "c->a = set_nz(c, c->x);", "TYA": "c->a = set_nz(c, c->y);",
    "TSX": "c->x = set_nz(c, c->s);", "TXS": "c->s = c->x;", "INX": "c->x = set_nz(c, (uint8_t)(c->x + 1));",
    "INY": "c->y = set_nz(c, (uint8_t)(c->y + 1));", "DEX": "c->x = set_nz(c, (uint8_t)(c->x - 1));", "DEY": "c->y = set_nz(c, (uint8_t)(c->y - 1));",
    "CLC": "c->c = 0;", "SEC": "c->c = 1;", "CLV": "c->v = 0;", "CLD": "c->d = 0;", "SED": "c->d = 1;", "SEI": "c->i = 1;",
    "CLI": "c->i = 0; c->event = 0;", "PHA": "push(n, c->a);", "PLA": "c->a = set_nz(c, pull(n));", "PHP": "push(n, get_p(c) | 0x30);",
    "PLP": "set_p(c, pull(n)); c->event = 0;", "NOP": "",
}


class Game:
    """Finds the code of one release, starting from the vectors and following every way on."""

    def __init__(self, rom, seeds):
        self.rom, self.found, self.seen, self.work = rom, {}, set(), deque()
        for vector in (0xFFFA, 0xFFFC, 0xFFFE):
            self.follow(self.word(FIXED, vector), None, None)
        for bank, address in seeds:
            window = bank if bank != FIXED else None
            self.follow(address, window, window)
        while self.work:
            self.trace(*self.work.popleft())

    def byte(self, bank, address):
        return self.rom.prg[bank * BANK + (address & 0x3FFF)]

    def word(self, bank, address):
        return self.byte(bank, address) | self.byte(bank, address + 1) << 8

    def follow(self, address, window, home):
        """Window is the bank at $8000 if known, home the one the game will go back to."""
        if address < 0x8000 or (address < 0xC000 and window is None):
            return
        state = (address, window, home)
        if state not in self.seen:
            self.seen.add(state)
            self.work.append(state)

    def trace(self, address, window, home):
        """One stretch of code, up to where it cannot go on."""
        a = None  # its value, where that is certain
        while True:
            bank = FIXED if address >= 0xC000 else window
            opcode = self.byte(bank, address)
            name, mode, _, _ = m6502.OPS[opcode]
            size = m6502.LENGTH[mode]
            if not m6502.official(opcode) or name == "BRK" or (address & 0x3FFF) + size > BANK:
                return  # data, or something for the interpreter
            operand = int.from_bytes(bytes(self.byte(bank, address + i) for i in range(1, size)), "little")
            self.found[bank, address] = (opcode, operand)
            after = address + size
            if name in ("RTS", "RTI") or (name == "JMP" and mode == "ind"):
                return
            if name in ("JMP", "JSR"):
                if operand in JUMP_TABLES:
                    self.follow(operand, window, home)
                    if name == "JSR":
                        self.read_table(bank, after, window, home)
                    return
                if operand == SET_BANK and a is not None:
                    window = home = a & 7
                elif operand == SHOW_BANK and a is not None:
                    window = a & 7
                elif operand == HOME_BANK:
                    window = home
                self.follow(operand, window, home)
                if name == "JMP":
                    return
                a = None
            elif name in BRANCHES:
                self.follow(after + (operand ^ 0x80) - 0x80, window, home)
            elif name == "LDA":
                a = operand if mode == "imm" else None
            elif name in ("TXA", "TYA", "PLA", "ADC", "SBC", "AND", "ORA", "EOR") or mode == "acc":
                a = None
            address = after
            if address >= 0x10000 or (address >= 0xC000) != (bank == FIXED):
                return
            state = (address, window, home)
            if state in self.seen:
                return
            self.seen.add(state)

    def read_table(self, bank, at, window, home):
        """The table ends where the first of its routines behind it begins."""
        end = (at & 0xC000) + BANK
        while at + 1 < end:
            target = self.word(bank, at)
            if target < 0x8000 and end & 0x3FFF == 0:
                return
            if at < target < end:  # some tables have holes, with anything in them
                end = target
            self.follow(target, window, home)
            at += 2


def signed(value):
    return (value ^ 0x80) - 0x80


def address_code(mode, operand):
    """C that sets ea, and cross if a page border costs a cycle; and what is known of ea."""
    if mode in ("zp", "abs"):
        return "", f"0x{operand:04X}"
    if mode in ("zpx", "zpy"):
        return "", f"(uint8_t)(0x{operand:02X} + c->{mode[2]})"
    if mode in ("abx", "aby"):
        return f"const uint16_t ea = (uint16_t)(0x{operand:04X} + c->{mode[2]}); const unsigned cross = (ea >> 8) != 0x{operand >> 8:02X}; ", "ea"
    if mode == "izx":
        return f"const uint16_t ea = zero_word(n, (uint8_t)(0x{operand:02X} + c->x)); ", "ea"
    if mode == "izy":
        return f"const uint16_t base = zero_word(n, 0x{operand:02X}); const uint16_t ea = (uint16_t)(base + c->y); const unsigned cross = (ea ^ base) >> 8 != 0; ", "ea"
    raise ValueError(mode)


def translate(opcode, operand, address, jump):
    name, mode, cycles, slower = m6502.OPS[opcode]
    after = address + m6502.LENGTH[mode]
    if name in BRANCHES:
        target = after + signed(operand)
        taken = 3 + (target >> 8 != after >> 8)
        return f"if ({BRANCHES[name]}) {{ c->cycles += {taken}; {jump(target)} }} c->cycles += 2;"
    if name == "JMP" and mode == "abs":
        return f"c->cycles += 3; {jump(operand)}"
    if name == "JMP":
        high = operand & 0xFF00 | (operand + 1) & 0xFF  # the 6502 stays within the page
        return f"c->pc = (uint16_t)(rd(n, 0x{operand:04X}, 3) | rd(n, 0x{high:04X}, 4) << 8); c->cycles += 5; continue;"
    if name == "JSR":
        return f"push(n, 0x{(after - 1) >> 8:02X}); push(n, 0x{(after - 1) & 0xFF:02X}); c->cycles += 6; {jump(operand)}"
    if name == "RTS":
        return "c->pc = (uint16_t)(pull_word(n) + 1); c->cycles += 6; continue;"
    if name == "RTI":
        return "set_p(c, pull(n)); c->pc = pull_word(n); c->cycles += 6; c->event = 0; continue;"
    if name in SIMPLE:
        return f"{SIMPLE[name]} c->cycles += {cycles};"
    if mode == "acc":
        return f"c->a = op_{name.lower()}(c, c->a); c->cycles += 2;"
    if mode == "imm":
        return f"op_{name.lower()}(c, 0x{operand:02X}); c->cycles += 2;"
    setup, ea = address_code(mode, operand)
    fast = mode in ("zp", "zpx", "zpy") or (mode == "abs" and operand < 0x2000)
    if fast and mode == "abs":
        ea = f"0x{operand & 0x7FF:04X}"
    if name in WRITES:
        register = f"c->{name[2].lower()}"
        if fast:
            return f"n->ram[{ea}] = {register}; c->cycles += {cycles};"
        unused = "(void)cross; " if "cross" in setup else ""
        return f"{{ {setup}{unused}wr(n, {ea}, {register}, {cycles - 1}); c->cycles += {cycles}; }}"
    if name in CHANGES:
        if fast:
            return f"{{ uint8_t *at = &n->ram[{ea}]; *at = op_{name.lower()}(c, *at); c->cycles += {cycles}; }}"
        unused = "(void)cross; " if "cross" in setup else ""
        return f"{{ {setup}{unused}const uint8_t old = rd(n, {ea}, {cycles - 3}); wr(n, {ea}, old, {cycles - 2}); wr(n, {ea}, op_{name.lower()}(c, old), {cycles - 1}); c->cycles += {cycles}; }}"
    value = f"n->ram[{ea}]" if fast else f"rd(n, {ea}, {cycles - 1}{' + cross' if slower else ''})"
    return f"{{ {setup}op_{name.lower()}(c, {value}); c->cycles += {cycles}{' + cross' if slower else ''}; }}"


def write_bank(game, bank, out):
    code = {address: what for (b, address), what in game.found.items() if b == bank}
    function = f"{game.rom.release}_bank{bank}"

    targets = set()

    def jump(target):
        if target in code:
            targets.add(target)
            return f"goto L{target:04X};"
        return f"c->pc = 0x{target:04X}; return;"

    lines, previous = [], None
    for address in sorted(code):
        opcode, operand = code[address]
        # Where the code before does not run into this, it jumps there or has ended.
        if previous is not None and previous != address:
            lines.append(f"    {jump(previous)}")
        listing = m6502.text(opcode, operand, address)
        body = translate(opcode, operand, address, jump)
        lines.append((address, f"    case 0x{address:04X}: STEP(0x{address:04X}) {body} /* {listing} */"))
        ends = m6502.OPS[opcode][0] in ("JMP", "JSR", "RTS", "RTI")
        previous = None if ends else address + m6502.LENGTH[m6502.OPS[opcode][1]]
    if previous is not None:
        lines.append(f"    {jump(previous)}")
    text = [f"/* Translated from the ROM by tools/recomp.py. Holds the original game's code: do not share. */",
            '#include "nes/ops.h"', "", f"void {function}(Nes *n);", f"void {function}(Nes *n) {{", "    Cpu *const c = &n->cpu;",
            "    for (;;) switch (c->pc) {", "    default: return;"]
    for line in lines:
        if isinstance(line, tuple):
            address, line = line
            if address in targets:
                line = f"    L{address:04X}:\n{line}"
        text.append(line)
    text += ["    }", "}", ""]
    (out / f"{function}.c").write_text("\n".join(text), encoding="utf-8", newline="\n")
    return len(code)


def read_seeds(path):
    """Lines of bank:address, where analysis alone does not find the code."""
    if not path.exists():
        return []
    lines = (line.split("#")[0].strip() for line in path.read_text(encoding="utf-8").splitlines())
    return [(int(b, 16), int(a, 16)) for b, a in (line.split(":") for line in lines if line)]


def main():
    folder, out = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
    seeds = pathlib.Path(sys.argv[3]) if len(sys.argv) > 3 else pathlib.Path("seeds")
    out.mkdir(parents=True, exist_ok=True)
    roms = romfile.find(folder) if folder.is_dir() else {}
    declared, listed = [], []
    for release in romfile.RELEASES.values():
        names = [f"{release}_bank{b}" for b in range(FIXED + 1)]
        if release not in roms:
            for name in names:  # the build lists these files, whichever ROMs there are
                (out / f"{name}.c").write_text("typedef int nothing_here;\n", encoding="utf-8", newline="\n")
            continue
        game = Game(roms[release], read_seeds(seeds / f"{release}.txt"))
        counts = [write_bank(game, bank, out) for bank in range(FIXED + 1)]
        print(f"{release}: {sum(counts)} instructions, by bank {counts}")
        declared += [f"void {name}(Nes *n);" for name in names]
        listed.append(f'    {{ "{release}", {{ {", ".join(names)} }} }},')
    table = ['#include "nes/recompiled.h"', "", *declared, "", "const Recompiled recompiled_games[] = {", *listed, "    { 0 },", "};", ""]
    (out / "recompiled.c").write_text("\n".join(table), encoding="utf-8", newline="\n")
    if not roms:
        print(f"No ROM in {folder}: building without translated code, so the interpreter runs everything.")


if __name__ == "__main__":
    main()
