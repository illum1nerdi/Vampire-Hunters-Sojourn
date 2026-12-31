cmake_minimum_required(VERSION 3.20)
project(VampireHuntersSojourn LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

# Use an installed SDL3 when there is one, else build it from source.
find_package(SDL3 3.4 CONFIG QUIET)
if(NOT SDL3_FOUND)
    include(FetchContent)
    FetchContent_Declare(SDL3 GIT_REPOSITORY https://github.com/libsdl-org/SDL.git GIT_TAG release-3.4.22 GIT_SHALLOW ON)
    FetchContent_MakeAvailable(SDL3)
endif()

if(MSVC)
    add_compile_options(/W4)
else()
    add_compile_options(-Wall -Wextra)
endif()

# Finding, unpacking and checking the player's own ROM file, for the game and the reference.
add_library(files STATIC src/game/rom.c src/platform/romfile.c src/platform/zip.c src/platform/folder.c src/platform/colors.c)
target_include_directories(files PUBLIC src)
target_link_libraries(files PUBLIC SDL3::SDL3)

# The new game's rules and drawing: plain C with no platform code.
add_library(game STATIC src/game/game.c src/game/simon.c src/game/weapons.c src/game/front.c src/game/password.c src/game/screen.c src/game/actor.c src/game/ending.c src/game/tale.c src/game/grave.c src/game/easel.c src/game/title.c src/game/meadow.c src/game/wall.c src/game/enemies.c src/game/bosses.c src/game/places.c src/game/clock.c src/game/box.c src/game/dialog.c src/game/words.c src/game/letters.c src/game/menu.c src/game/atlas.c src/game/save.c src/game/journal.c src/game/goods.c src/game/motion.c src/game/world.c src/game/picture.c src/game/render.c src/game/hud.c src/game/looks.c src/game/figure.c src/game/snes.c src/game/people.c src/game/items.c src/game/scenery.c src/game/palettes.c src/game/weather.c src/game/changes.c src/game/sound.c src/game/chip.c src/game/arrange.c src/game/tunes.c src/game/band.c src/game/askbox.c src/game/road.c)
target_link_libraries(game PUBLIC files)
if(UNIX)
    target_link_libraries(game PUBLIC m)
endif()

# The game in its window.
add_executable(VampireHuntersSojourn src/main.c src/platform/input.c src/platform/askrom.c src/platform/speaker.c src/platform/tube.c src/platform/signal.c src/platform/settings.c src/platform/saves.c)
target_link_libraries(VampireHuntersSojourn PRIVATE game)
if(WIN32)
    set_target_properties(VampireHuntersSojourn PROPERTIES WIN32_EXECUTABLE ON)
    add_custom_command(TARGET VampireHuntersSojourn POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:SDL3::SDL3> "$<TARGET_FILE_DIR:VampireHuntersSojourn>")
    # MSYS2's SDL3.dll needs this one as well.
    get_filename_component(compiler_folder "${CMAKE_C_COMPILER}" DIRECTORY)
    if(EXISTS "${compiler_folder}/libiconv-2.dll")
        add_custom_command(TARGET VampireHuntersSojourn POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "${compiler_folder}/libiconv-2.dll" "$<TARGET_FILE_DIR:VampireHuntersSojourn>")
    endif()
endif()

# For the checks: the new game without a window.
add_executable(sim tests/sim.c)
target_link_libraries(sim PRIVATE game)
add_executable(hud_check tests/hud_check.c)
target_link_libraries(hud_check PRIVATE game)
add_executable(weapon_check tests/weapon_check.c)
target_link_libraries(weapon_check PRIVATE game)
add_executable(dialog_check tests/dialog_check.c)
target_link_libraries(dialog_check PRIVATE game)
add_executable(ending_check tests/ending_check.c)
target_link_libraries(ending_check PRIVATE game)
add_executable(journal_check tests/journal_check.c)
target_link_libraries(journal_check PRIVATE game)
add_executable(menu_check tests/menu_check.c src/platform/saves.c)
target_link_libraries(menu_check PRIVATE game)
add_executable(looks_check tests/looks_check.c)
target_link_libraries(looks_check PRIVATE game)
add_executable(people_check tests/people_check.c)
target_link_libraries(people_check PRIVATE game)
add_executable(scenery_check tests/scenery_check.c)
target_link_libraries(scenery_check PRIVATE game)
add_executable(title_check tests/title_check.c)
target_link_libraries(title_check PRIVATE game)
add_executable(sky_check tests/sky_check.c)
target_link_libraries(sky_check PRIVATE game)
add_executable(wide_check tests/wide_check.c)
target_link_libraries(wide_check PRIVATE game)
add_executable(music_check tests/music_check.c)
target_link_libraries(music_check PRIVATE game)
add_executable(ask_check tests/ask_check.c src/platform/askrom.c src/platform/input.c src/platform/tube.c src/platform/signal.c)
target_link_libraries(ask_check PRIVATE game)
add_executable(signal_check tests/signal_check.c src/platform/signal.c src/platform/settings.c)
target_link_libraries(signal_check PRIVATE game)

# The original game, translated from the ROM, to compare the new one with. No code is shared with it.
option(REFERENCE "Build the original as a reference; needs Python and your own ROM" ON)
if(REFERENCE)
    add_subdirectory(reference)
    # Plays a whole game in both at once, from a script of buttons.
    add_executable(whole tests/whole.c tests/pair.c)
    target_link_libraries(whole PRIVATE game nes files)
    # Listens in on the original's sound code, which needs a linker that can put a function in another's place.
    if(NOT MSVC AND NOT APPLE)
        add_executable(sound_check tests/sound_check.c)
        target_link_libraries(sound_check PRIVATE game nes)
        target_link_options(sound_check PRIVATE -Wl,--wrap=apu_write)
    endif()
endif()
