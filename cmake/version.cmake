# The game's version is 0.X, and X goes up by one with each release: raise it in the commit that is
# released. android/app/build.gradle reads this line as well.
set(VERSION 0.3)

set(GAME_VERSION "" CACHE STRING "Another version, for tests")
if(GAME_VERSION)
    set(VERSION ${GAME_VERSION})
endif()
