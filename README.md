# Vampire Hunter's Sojourn

A rebuild of the NES game *Castlevania II: Simon's Quest* for PC, Mac, Linux and Android, with better
graphics and sound in the style of the NES's last years, and a list of fixes. It is at its very start.

**You need your own copy of the game.** Put your `.nes` file, or a `.zip` with it, in a folder named
`game-data` or `rom` beside this file. Git ignores both. The USA and European cartridges work; the
Japanese disk version doesn't yet. No ROM, and nothing taken from one, is in this repository.

## What is here

- `reference/`: the original game, translated from your ROM to C when you build it, and running on
  SDL3. It shows how the original behaves. See [reference/README.md](reference/README.md).
- `src/`: the new game. So far Simon walks, jumps, climbs stairs and whips through the first town and
  the roads on both sides of it. There are no people, enemies, items, night or sound yet, and the doors
  of the houses don't open. `src/game/changes.def` lists every way in which it differs from the
  original, each with its own switch.
- `tests/`: checks that play the new game beside the original.

## Building

You need Git, CMake 3.20 or later, Ninja, Python 3 and a C compiler. So far it is built and tested on
Windows with GCC from [MSYS2](https://www.msys2.org/). In its MINGW64 shell:

```sh
pacman -S git mingw-w64-x86_64-gcc mingw-w64-x86_64-cmake mingw-w64-x86_64-ninja mingw-w64-x86_64-python mingw-w64-x86_64-sdl3
cmake -S . -B build -G Ninja
cmake --build build
```

If SDL3 3.4 or later isn't installed, CMake downloads and builds it. The new game is then
`build/VampireHuntersSojourn.exe`, and the original `build/SimonsQuestReference.exe`. The second one
holds the original's code, so don't share it.

## Playing

| | Keyboard | Controller |
|---|---|---|
| Walk, climb, kneel | arrows or WASD | D-pad or left stick |
| Jump | X, K or Space | the lower button (A on an Xbox controller) |
| Whip | Z or J | the left button (X on an Xbox controller) |
| Pause | Enter | Start |

F1 switches between the new game's changes and the original's way, F5 starts over, F11 fills the
screen and Escape quits. Options: a ROM file, `--original` (starts with all changes off),
`--fullscreen`, and for tests `--mute`, `--hidden`, `--steps N` and `--shot FILE.bmp`.

## Checking it against the original

```sh
python tests/compare.py build/play.exe build/sim.exe "game-data/your ROM.zip" --walks 11 --steps 2000
```

It presses the same random buttons in both and compares Simon, his whip, the view and the picture at
every step, with all changes off. The steps have to be the same. These differences between the
pictures are known:

- The original shows bits of other rows, or their colors, in the top 13 and lowest 11 lines, where a
  television of its time showed nothing. The check leaves those lines out. Now and then such colors
  reach up to five lines higher; the check counts those pictures as different.
- The original leaves out sprites when there are more than eight on a line. The new game never does.
- The swamp's flash starts and stops one picture earlier in the original.
- The splash of a fall into a pit isn't drawn yet.

## Legal

This is an unofficial fan project. It is not connected with or endorsed by Konami, to whom
*Castlevania* and its names belong.
