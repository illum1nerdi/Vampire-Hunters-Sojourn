# How the game updates itself

`src/platform/update.c` asks GitHub for the latest release on a thread of its own, so the title never waits for it.
`src/game/news.c` is the box in the main menu, and `follow_update` in `src/main.c` stands between the two. When the game
starts it looks by itself, says something only if there is a newer version, and offers it once. The upper button (Y) looks
again and always answers. Both belong to the main menu of the new game: with the switch `menus` off there is no box.

`src/platform/fetch.c` downloads with what the system has: WinHTTP on Windows, Java's classes on Android, curl or wget on
Linux. `src/platform/release.c` reads GitHub's answer, and takes only a file from this repository's releases that has a
SHA-256 sum. A download is used only if its size and sum are right. After that:

- **Windows:** the zip is unpacked into `VampireHuntersSojourn-update` beside the program. The new program is started once
  with `--is-version` and must confirm its version. Then the files change places by renaming. If one can't, all go back.
- **Linux:** the new AppImage is written beside the old one, tried the same way, and renamed over it.
- **Android:** the app goes to Android's installer, which asks the player and refuses any other key.

So `--is-version` must stay in `src/main.c`, or older games refuse to update. The sum comes from GitHub too: on Windows and
Linux, whoever can change the releases can change the game.

Some copies never replace themselves and don't look on their own: one that lies in a build folder on Windows, one that is no
AppImage on Linux, an app signed with a PC's debug key, and one that RecompLauncher started, whose rules leave updates to
the launcher. The Y button still tells such a copy's player what is new. With `--hidden`, `--steps` or `--original` nothing
looks by itself.

`build/update_check ROM` tries versions, sums, damaged answers and the box; given an empty folder as well, it puts pictures
there. `tests/compare_update.py` updates real packages from a stand-in for GitHub on the same PC, with everything that can
go wrong. Its packages are built with `-DGAME_VERSION` and `-DUPDATE_SOURCE`, which a release must never have.
