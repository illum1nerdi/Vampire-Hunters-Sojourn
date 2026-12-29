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
add_library(game STATIC src/game/game.c src/game/simon.c src/game/world.c src/game/picture.c src/game/render.c src/game/hud.c src/game/changes.c)
target_link_libraries(game PUBLIC files)

# For the checks: the new game without a window.
add_executable(sim tests/sim.c)
target_link_libraries(sim PRIVATE game)
add_executable(hud_check tests/hud_check.c)
target_link_libraries(hud_check PRIVATE game)

# The original game, translated from the ROM, to compare the new one with. No code is shared with it.
option(REFERENCE "Build the original as a reference; needs Python and your own ROM" ON)
if(REFERENCE)
    add_subdirectory(reference)
endif()
