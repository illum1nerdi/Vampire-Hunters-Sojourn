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

# The original's code, translated from the player's ROMs into the build folder. It is the game's
# own code, so it stays out of the repository.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(ROM_FOLDER "${CMAKE_SOURCE_DIR}/game-data" CACHE PATH "Folder with your own ROM files, .nes or .zip")
set(GENERATED "${CMAKE_BINARY_DIR}/generated")
set(TRANSLATED "${GENERATED}/recompiled.c")
foreach(release usa europe)
    foreach(bank RANGE 7)
        list(APPEND TRANSLATED "${GENERATED}/${release}_bank${bank}.c")
    endforeach()
endforeach()
file(GLOB ROM_FILES CONFIGURE_DEPENDS "${ROM_FOLDER}/*.nes" "${ROM_FOLDER}/*.zip")
file(GLOB SEED_FILES CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/seeds/*.txt")
add_custom_command(OUTPUT ${TRANSLATED}
    COMMAND Python3::Interpreter "${CMAKE_SOURCE_DIR}/tools/recomp.py" "${ROM_FOLDER}" "${GENERATED}" "${CMAKE_SOURCE_DIR}/seeds"
    DEPENDS tools/recomp.py tools/m6502.py tools/rom.py ${ROM_FILES} ${SEED_FILES}
    COMMENT "Translating the original's code" VERBATIM)

# The console and the translated game: plain C with no platform code.
add_library(nes STATIC src/nes/nes.c src/nes/interpret.c src/nes/ppu.c src/nes/apu.c src/nes/rom.c ${TRANSLATED})
target_include_directories(nes PUBLIC src)
if(NOT MSVC)
    set_source_files_properties(${TRANSLATED} PROPERTIES COMPILE_OPTIONS "-Wno-unused-label;-Wno-implicit-fallthrough")
endif()
if(UNIX)
    target_link_libraries(nes PUBLIC m)
endif()

add_library(files STATIC src/platform/romfile.c src/platform/zip.c src/platform/folder.c src/platform/colors.c)
target_link_libraries(files PUBLIC nes SDL3::SDL3)

# Runs the game without a window, from a list of button presses.
add_executable(play tests/play.c)
target_link_libraries(play PRIVATE files)
