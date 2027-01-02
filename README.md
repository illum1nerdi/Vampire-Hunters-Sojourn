# Vampire Hunter's Sojourn

<p align="center"><img src="assets/road.png" alt="Vampire Hunter's Sojourn: a hunter with a torch looks up at a ruined castle before the moon" width="640"></p>

A rebuild of the NES game *Castlevania II: Simon's Quest* for PC, Mac, Linux and Android, with better
graphics and sound in the style of the NES's last years, and a list of fixes. It can be played from the title to the endings.

**You need your own copy of the game.** The first time it starts, the game asks for your `.nes` file, or a
`.zip` with it: choose it, or drop it on the window. It remembers which one you took. A file in a folder named
`game-data` or `rom` beside this one is found without asking. Git ignores both
folders. The USA and European cartridges work; the
Japanese disk version doesn't yet. No ROM, and nothing taken from one, is in this repository.

## Downloads

Take the file for your system from the [latest release](https://github.com/illum1nerdi/Vampire-Hunters-Sojourn/releases/latest):

- **Windows:** unpack `...-Windows-x64.zip` into a folder of its own and start `VampireHuntersSojourn.exe`. The program isn't signed, so Windows may warn you the first time.
- **Linux:** make `...-Linux-x64.AppImage` executable and start it. It is for 64-bit PCs with a system from 2022 or later. If no file selector opens, it names the folder to put your ROM in.
- **Android:** open `...-Android.apk` on a phone or handheld with Android 7 or later, and allow the installation when Android asks. **It needs a controller or a keyboard:** there are no touch controls yet. The phone's Back opens and closes the menus. Save before you leave the app. Uninstalling it deletes your saved games.

When a newer version is out, the main menu offers it, and the game [updates itself](docs/updates.md) if you say yes: it downloads the file from this
page, checks it, takes its place and starts again. On Android the system asks you once more. The upper button (Y) in the main menu looks at any time. For this the game asks
GitHub for the latest release when it starts; without internet it starts as always.
Version 0.1 can't do this yet: download the next one yourself.

A new version takes the old one's place: your saved games and options are kept elsewhere, in `%APPDATA%\Vampire Hunters Sojourn` on
Windows and `~/.local/share/Vampire Hunters Sojourn` on Linux.

## What is here

- `reference/`: the original game, translated from your ROM to C when you build it, and running on
  SDL3. It shows how the original behaves. See [reference/README.md](reference/README.md).
- `src/`: the new game. Simon walks, jumps, climbs stairs and whips through the towns,
  roads and mansions, by day and by night. Their enemies are there, hurt him,
  can be slain and leave hearts, and he reaches new levels. The two masters of mansions guard what they
  do in the original. The ferry crosses the lake, the hermit comes for garlic, and he who kneels long enough with the
  right crystal finds the hidden ways and the whirlwind. In his castle Dracula waits, and
  the days it took to slay him choose one of three endings: 15 or more, 8 to 14, or fewer. In the new game they get worse the longer it took (`src/game/tale.c`, `src/game/grave.c`). The people of the towns talk in a wide blue box, in new words
  after what the Japanese game says (`src/game/words.c`), the doors of
  their houses open by day, and merchants sell what they do in the original. The mansions
  have their moving blocks, spikes and hidden books, and the orbs with Dracula's parts. The main menu continues the game saved last, starts a new one, loads one or takes a password, and quits, and shows the game's version. Start opens five menus: what he has,
  a journal of the clues he heard and read, a map of where he has been, the options, and three saved games. He throws every weapon there is, uses laurels and garlic,
  and breaks blocks with holy water or the nail. The game starts with the original's title. When his lives
  are gone he can go on where he was or see his password, and Load Game takes passwords, also those
  from the original. All of it has the original's sounds. Its
  music is the original's with more parts around it, as a cartridge with the MMC5 chip could have played it.
  A window at the top right shows the sun or the moon on its way, and the day. When night falls play stops for the
  original's text in full sight, then all turns dark at once and monsters stand where the people were; in the morning
  it goes the other way.
  Merchants say what a thing does and costs, and don't sell him what he has or a whip worse than his.
  `src/game/changes.def` lists every way in which it differs from the
  original, each with its own switch.
  `src/game/looks.c` shades the enemies in three more looks, True colors, Darker and SNES colors, worked out
  from your ROM while the game runs; `src/game/snes.c` paints the last one. `src/game/people.c` paints Simon, the people and his weapons in the SNES's colors, `src/game/items.c` what lies around and the small pictures in the menus and shops,
  up to 15 for each figure, `src/game/hud.c` draws the HUD and the sky window in them too, and `src/game/scenery.c` paints the scenes
  behind them in eight palettes of 15 for a room, with round candlelight in the towns at night. `src/game/weather.c` moves what lives in them: water, grass, clouds,
  ground fog, candles, drips, falling leaves and dust.
  `src/game/title.c` paints the title and the start menu in the SNES's colors, `src/game/wall.c` the password screens and the words after a lost life, and `src/game/meadow.c` the grave at the lake in the new endings, all with the help of `src/game/easel.c`.
  `src/game/arrange.c` reads the tunes from your ROM and makes the fuller music when the game starts;
  `src/game/tunes.c` says what each tune gets.
- `tools/art/road.py`: draws the picture above, which also stands behind the first start's box (`src/game/road.c`).
- `tests/`: checks that play the new game beside the original, and checks of the first start, the 16:9 picture, the HUD, the sub weapon's buttons, the talk and shop box, the menus and saved games, the journal's clues, the enemies' looks, the CRT's signal, Simon's and the people's painting, the painted scenes, the painted title, password screens and endings, the updates, the sound, and the fuller music.

## Legal

This is an unofficial fan project. It is not connected with or endorsed by Konami, the owner of *Castlevania* and its names.

## Building

You need Git, CMake 3.20 or later, Ninja, Python 3 and a C compiler. It is built and tested on Windows
with GCC from [MSYS2](https://www.msys2.org/), and on Ubuntu 22.04. In the MINGW64 shell of MSYS2:

```sh
pacman -S git mingw-w64-x86_64-gcc mingw-w64-x86_64-cmake mingw-w64-x86_64-ninja mingw-w64-x86_64-python mingw-w64-x86_64-sdl3
cmake -S . -B build -G Ninja
cmake --build build
```

On Linux only the two `cmake` lines are needed, and the programs have no `.exe`. If SDL3 3.4 or later
isn't installed, CMake downloads and builds it. That stops with the name of any package SDL3 misses;
the game doesn't need XTEST, so `-DSDL_X11_XTEST=OFF` does instead of that one. In WSL, take the Windows
folders out of `PATH` first, or CMake may find the SDL3 of MSYS2. With an NVIDIA card in WSL the program
can crash as it closes: that is in the driver, and `LIBGL_ALWAYS_SOFTWARE=1` avoids it.

The new game is then `build/VampireHuntersSojourn.exe`, and the original `build/SimonsQuestReference.exe`. The second one
holds the original's code, so don't share it.

## Playing

| | Keyboard | Controller |
|---|---|---|
| Walk, climb, kneel | arrows or WASD | D-pad or left stick |
| Jump | X, K or Space | the lower button (A on an Xbox controller) |
| Enter a house or mansion | Up, before its door; houses open by day | the same |
| Whip, start a talk | Z or J | the left button (X on an Xbox controller) |
| In a talk or a shop: go on, answer | Z or J | the lower button (A on an Xbox controller) |
| Leave a talk or a shop | X, K or Space | the right button (B on an Xbox controller) |
| Throw or use the sub weapon | C or L | the upper button (Y on an Xbox controller) |
| The next sub weapon, the one before | E, Q | right shoulder, left shoulder |
| The menus: open, close | Enter | Start |
| In the menus: next page, the one before | E, Q | right shoulder, left shoulder |
| Choose, take back | whip, jump | the lower button, the right button |
| The map: open, close | Backspace | Select or Back |
| Switch between the painted picture and the original's | F1, which switches the rules too | press the right stick (R3) |
| Title and main menu: choose, go on | Up and Down or Backspace, Enter or whip | the same, the lower button or Start |
| Main menu: look for a newer version | Y | the upper button (Y on an Xbox controller) |
| Password: choose a sign, type it, take it back | arrows, jump, whip | D-pad, the lower button, the right button |

The buttons go by their place, so on a controller with Nintendo's letters B jumps and confirms, Y whips and A takes
back. That holds for a Retroid handheld too, in its Retro style as in its Xbox style.
`build/pad_check.exe "game-data/your ROM.zip"` tries them all with virtual controllers.

In the original up and the whip's button throw the sub weapon. The option Up and whip throws brings that back beside
the new button, and without Modern Play it is the only way.

F1 switches between the new game's changes and the original's way, F2 goes through the enemies' four
looks (the game starts with SNES colors), F10 switches the CRT television on and off, F9 goes through its
signals, F5 goes back to the title, F11 fills the
screen and Escape quits. Options: a ROM file, `--original` (starts with all changes off),
`--fullscreen`, `--look N` (the enemies' look, 0 to 3), `--no-crt` (starts with plain pixels), `--no-wide` (starts in the original's shape),
`--signal RF` (or `RCA`, `SVHS`, `RGB`), `--options FILE` (keeps the options there), `--saves FOLDER` (keeps the saved games there), and for tests `--mute`, `--hidden`, `--steps N` and `--shot FILE.bmp`.

## The picture

The picture goes through a simulated CRT television, wired with an RCA (composite) cable.
`src/platform/signal.c` makes the signal and takes it apart again, for each cable in its own way: RF adds
snow, a faint second picture and lines that waver; SVHS (S-Video) carries the brightness apart from the
colors; RGB loses nothing. `src/platform/tube.c` adds the glass. Without the television the dots are square
and a whole number of the screen's, or in the wide picture as wide as a television's, so that it fills the screen.

The picture is 16:9: more of the world shows at both sides, and enemies come in at the new edges. Rooms of one
screen, menus and text boxes stand in the middle. On a wider screen there is black at the sides, on a narrower one
above and below. Widescreen in the options brings the original's shape back, `--original` starts with it, and
F1 leaves it as it is. Nothing beside the original's view hurts him or can be hit, and his weapons fly no
farther than they did. `game_sight` in `src/game/game.c` tells what is seen. A check runs through every room with it:
nobody may appear in sight or jump about, and the middle must look as it does in the original's shape:

```sh
build/wide_check.exe "game-data/your ROM.zip"
```

The options are kept in `options.txt` in the game's
folder, and saved games beside it as `save1.dat` to `save3.dat`; runs with `--hidden` neither read nor change
them, unless `--options` names a file and `--saves` a folder. The television is
no part of the original's way, so F1 and `--original` leave it as it is. To check the signal and
the options, with a file they may be written to:

```sh
build/signal_check.exe build/options-test.txt
```

## Checking it against the original

```sh
python tests/compare.py build/play.exe build/sim.exe "game-data/your ROM.zip" --walks 11 --steps 2000
```

It presses the same random buttons in both and compares Simon, his whip, weapons and things, the enemies and people, the text boxes, the time, the
view and the picture at every step, with all changes off. The original's random numbers are fed to the
new game. Enemies that the new game doesn't have yet are kept away from the original
(`src/game/enemies.c` says which it has). `--pauses` puts in pauses, gives him things
to choose and lets him throw them; `--weapon N` and `--relic N` say which he starts with.
`--title` starts at the title, with new games and with right and wrong passwords, and `--last-life` leads
to the end of the game. `--trade` lets him stay near people to talk and
buy, and `--who AE:04` puts someone else in place of the first one there: a type and a number from the
original's lists, here the merchant with the dagger. `--special kneel`, with `--relic`, waits for the hidden
ways and the whirlwind, `--special ferry` goes with the ferryman, and `--special fight` whips and throws a lot:
with `--at 1.6.2 --who 42:10` he meets the first master with little health left. `--put X,Y` says where he
starts. `--special fight --at 5.0.1` leads to Dracula, `--weak 1` lets him have little health, and `--day N` is
the day; with `--steps 9500` the ending is over too. The steps have to be the same. These differences between the
pictures are known:

- The original shows bits of other rows, or their colors, in the top 13 and lowest 11 lines, where a
  television of its time showed nothing. The check leaves those lines out. Now and then such colors
  reach up to five lines higher; the check counts those pictures as different.
- The original leaves out sprites when there are more than eight on a line, and changes in each picture
  which of two that overlap is in front. The new game shows all, always in the same order. The check
  finds these places dot by dot, and says how many pictures had them.
- The original has room for 64 sprites in all. The fight with Dracula can need more, most of all
  with flames burning, and it leaves out the rest. The new game shows all, and the check counts those
  pictures as different.
- When a button brings the title back, the original's picture jumps once. The check leaves that picture out.
- While the scene shakes, the original shows two columns of the scene's other end at the right edge.
  The check counts those pictures as different.
- The swamp's flash starts and stops one picture earlier in the original. The check leaves those
  pictures out, and the first two or three of each text box.
- When he lives again and the view starts half a block along, the original forgets one row or column of the
  scene as the view moves on, and shows what was there before. The new game draws it. The check counts
  those pictures as different.
- While a priest heals him, the health bar is one picture off now and then.
- Rarely the original draws a part of the next column at the edge one picture late.

One difference between the steps is known too: the check can't put him in 0.5.0, 2.7.0 or 3.3.0 at first,
as the original's view then isn't where it is when he walks in. Start beside them.

It also compares which music and effects play. The check lists each that is
off for six steps or more, but those don't make a walk fail: while the original loads a place, its music starts at
another moment than here,
and a sound may begin one step earlier or later, which can hide a drum or move a fade. When the original's console is behind, its music slows down too; the check does the same.

The sound has a check of its own too. It plays all the original's music and effects with the original's
code and with the new game's, and compares every number that goes to the sound chip. It opens no sound card:

```sh
build/sound_check.exe "game-data/your ROM.zip"
```

`build/music_check.exe` with the same ROM checks the fuller music: that it keeps the original's time, and that effects,
fades and switches to the original's music and back leave nothing behind.

One more check plays a whole game in both at once, from the title to an ending, and compares every step,
every picture, the sounds and each wall in the original's memory. `tests/whole-usa.txt` holds nothing but the
buttons, for the USA release. With `--steps-only` it leaves out the pictures and is faster:

```sh
build/whole.exe "game-data/your ROM.zip" tests/whole-usa.txt
```

Beside or below a room's last screen the original sometimes takes its own work memory for a part of the room.
Nobody gets there; the check says how many such tiles there were, and hands them to the new game.

The enemies' looks have a check of their own. It draws every enemy in every place's colors, and fails if
an outline changes, a color isn't the look's, or the result isn't the approved one:

```sh
build/looks_check.exe "game-data/your ROM.zip"
build/people_check.exe "game-data/your ROM.zip"
build/scenery_check.exe "game-data/your ROM.zip"
build/title_check.exe "game-data/your ROM.zip"
```

The scenes' check paints every room by day and by night. It also checks that what moves in the scenes stands still while the game does.

The new box for people and merchants has one too. It reads every text to its end, makes every trade with the
switches on and off, and checks that nobody moves meanwhile:

```sh
build/dialog_check.exe "game-data/your ROM.zip"
```

This one checks that he flashes for as long as nothing can hurt him, and only then:

```sh
build/safe_check.exe "game-data/your ROM.zip"
```

The new opening and endings have one that tells each ending to its last word, and checks that they are the original's with the switch off:

```sh
build/ending_check.exe "game-data/your ROM.zip"
```

Clues that he hears or reads are noted by subject in `src/game/journal.c`. Its check looks up in the ROM that each is
said where the note says so; with `list` at the end it prints them all:

```sh
build/journal_check.exe "game-data/your ROM.zip"
```

The sky window and the cut between day and night have one as well. It checks that all stand still for the text,
that no monster appears right beside Simon, and that the original's way is left with the switches off:

```sh
build/sky_check.exe "game-data/your ROM.zip"
```

The menus' check goes through every page, uses each thing, compares the map with the ROM's rooms, saves and loads,
and makes sure that a damaged file is refused. It needs a folder that it may write to:

```sh
build/menu_check.exe "game-data/your ROM.zip" build
```

## Legal

This is an unofficial fan project. It is not connected with or endorsed by Konami, to whom
*Castlevania* and its names belong.
