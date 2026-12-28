"""Lists the original's code from the player's own ROM, for reading while working on the game.

usage: disasm.py ROM BANK START [END]     (hexadecimal; the ROM may be in a zip file)
"""
import sys

import m6502
from rom import load


def main():
    rom = load(sys.argv[1])
    bank, at = int(sys.argv[2], 16), int(sys.argv[3], 16)
    end = int(sys.argv[4], 16) if len(sys.argv) > 4 else at + 0x40
    data = rom.prg[bank * 0x4000:][:0x4000]
    while at < end:
        code = data[at & 0x3FFF:][:3]
        size = m6502.LENGTH[m6502.OPS[code[0]][1]]
        operand = int.from_bytes(code[1:size], "little")
        print(f"{bank:02X}:{at:04X}  {code[:size].hex(' '):<9} {m6502.text(code[0], operand, at)}")
        at += size


if __name__ == "__main__":
    main()
