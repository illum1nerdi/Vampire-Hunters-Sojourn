# Vampire Hunter's Sojourn

A rebuild of the NES game *Castlevania II: Simon's Quest* for PC, Mac, Linux and Android, with better
graphics and sound in the style of the NES's last years, and a list of fixes. It is at its very start.

**You need your own copy of the game.** Put your `.nes` file, or a `.zip` with it, in a folder named
`game-data` or `rom` beside this file. Git ignores both. The USA and European cartridges work; the
Japanese disk version doesn't yet. No ROM, and nothing taken from one, is in this repository.

## What is here

- `reference/`: the original game, translated from your ROM to C when you build it, and running on
  SDL3. It shows how the original behaves. See [reference/README.md](reference/README.md).
- `src/`: the new game. So far it only finds and checks the ROM file. `src/game/changes.def` will list
  every way in which it differs from the original, each with its own switch.

## Building

You need Git, CMake 3.20 or later, Ninja, Python 3 and a C compiler. So far it is built and tested on
Windows with GCC from [MSYS2](https://www.msys2.org/). In its MINGW64 shell:

```sh
pacman -S git mingw-w64-x86_64-gcc mingw-w64-x86_64-cmake mingw-w64-x86_64-ninja mingw-w64-x86_64-python mingw-w64-x86_64-sdl3
cmake -S . -B build -G Ninja
cmake --build build
```

If SDL3 3.4 or later isn't installed, CMake downloads and builds it. The original is then
`build/SimonsQuestReference.exe`. It holds the game's code, so don't share it.

## Legal

This is an unofficial fan project. It is not connected with or endorsed by Konami, to whom
*Castlevania* and its names belong.
