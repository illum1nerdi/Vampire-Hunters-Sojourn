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
file(GLOB SEED_FILES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/seeds/*.txt")
add_custom_command(OUTPUT ${TRANSLATED}
    COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/tools/recomp.py" "${ROM_FOLDER}" "${GENERATED}" "${CMAKE_CURRENT_SOURCE_DIR}/seeds"
    DEPENDS tools/recomp.py tools/m6502.py tools/rom.py ${ROM_FILES} ${SEED_FILES}
    COMMENT "Translating the original's code" VERBATIM)
if(NOT MSVC)
    set_source_files_properties(${TRANSLATED} PROPERTIES COMPILE_OPTIONS "-Wno-unused-label;-Wno-implicit-fallthrough")
endif()

# The console and the translated game: plain C with no platform code.
add_library(nes STATIC nes/nes.c nes/interpret.c nes/ppu.c nes/apu.c nes/disk.c ${TRANSLATED})
target_include_directories(nes PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(nes PUBLIC files)
if(UNIX)
    target_link_libraries(nes PUBLIC m)
endif()

# In a window, with sound and controllers.
add_executable(SimonsQuestReference main.c diskfile.c)
target_link_libraries(SimonsQuestReference PRIVATE nes)

# Without a window, from a list of button presses.
add_executable(play play.c diskfile.c)
target_link_libraries(play PRIVATE nes)

foreach(program SimonsQuestReference play)
    set_target_properties(${program} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
endforeach()
if(WIN32)
    add_custom_command(TARGET SimonsQuestReference POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:SDL3::SDL3> "${CMAKE_BINARY_DIR}")
    # MSYS2's SDL3.dll needs this one as well.
    get_filename_component(compiler_folder "${CMAKE_C_COMPILER}" DIRECTORY)
    if(EXISTS "${compiler_folder}/libiconv-2.dll")
        add_custom_command(TARGET SimonsQuestReference POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "${compiler_folder}/libiconv-2.dll" "${CMAKE_BINARY_DIR}")
    endif()
endif()
