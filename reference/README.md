# The original as a reference

`tools/recomp.py` finds the original's 6502 code in your own ROM and translates every instruction to C.
`nes/` does what the console did for it: picture, sound, controller, bank switching. All of it was
written for this project. The translated code goes to `build/generated` and never into git. The new
game shares no code with it, except for finding the ROM file.

## Playing it

`build/SimonsQuestReference.exe [ROM]` picks the USA release if both are there.

| | Keyboard | Controller |
|---|---|---|
| Move | Arrows or WASD | D-pad or left stick |
| Jump (A) | X or Space | Lower button |
| Whip (B) | Z | Left button |
| Start, Select | Enter, Backspace | Start, Back |

P pauses, F5 starts over, F11 or Alt+Enter is full screen, Escape quits. A ROM can be dropped on the window.
`--mute` makes no sound: use it for every automatic run. `--hidden --frames N --shot FILE.bmp` runs
without showing a window and saves the last picture.

The Japanese release came on a disk, for the Famicom Disk System. It needs the disk's image, a .fds
file or a zip with one, and that machine's start program (BIOS), a file of 8192 bytes, both your own:

    build/SimonsQuestReference.exe DISK.zip --bios disksys.rom

F6 turns the disk over. The game asks for side B, in Japanese, when a new game starts.
Both files are only read, so what the game saves on its disk is gone when the window closes. The
disk's code comes and goes in memory, so all of it runs in the interpreter.

## Running it without a window

`build/play.exe ROM` takes a list of button presses and writes pictures, RAM, sound or a log of
everything. The options are at the top of `play.c`. It never opens a sound card. To start in another
area, hold its numbers in RAM while the first one loads:

    build/play.exe ROM --input keys.txt --frames 900 --poke 230 420 30 2 --poke 230 420 50 3 --shot 899 woods.bmp

with a `keys.txt` of `60 START`, `70 -`, `200 START`, `210 -`. $30 is the kind of area, $50 the area, $51 its section.

The disk runs here too, and `--side` turns it over:

    build/play.exe DISK.zip --bios disksys.rom --input keys.txt --frames 5000 --side 3400 - --side 3550 1 --shot 4900 town.bmp

## How the code is found

It follows the program from the console's three entry points, keeps track of which bank is switched
in, and reads the tables behind the game's two jump routines ($C5BB, and $9E7E for the music). What
is reached in other ways is listed in `seeds/`, addresses only. Whatever is still missed runs in an
interpreter, so a gap costs speed and nothing else.

## Checks

- `tools/routes.py build/play.exe ROM FOLDER` starts made-up players in all 96 area sections and runs
  the translation and the interpreter side by side. RAM, pictures and sound must be the same. Given a
  seeds file, it adds what was missed.
- `tools/crosscheck.py` compares with a translation by [nesrecomp](https://github.com/mstan/nesrecomp),
  which shares nothing with ours. It is under the PolyForm Noncommercial license, so it is only for
  this and stays out of git. Fetch it as Murderous Minarets' `reference/README.md` says, into this
  folder. Copy that project's `reference/CMakeLists.txt` to `reference/build-nesrecomp`, point it at
  `../nesrecomp`, and build.
- `tools/disasm.py` lists the original's code.

Known differences from nesrecomp, all explained:
- Ours is through the power-on sequence one picture earlier. The title screen's clock ($1D) and the
  music's ($A9) stay one ahead, the first until a level loads.
- $2E, the random number, counts idle time, so it depends on the exact cycle.
- Button presses reach the game at another moment of the picture, so an action can start one picture
  earlier or later. The two are the same again when it ends.
