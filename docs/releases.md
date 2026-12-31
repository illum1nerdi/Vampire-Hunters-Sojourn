# Putting out a release

The version is `0.X`, and X goes up by one with each release. Raise it in `cmake/version.cmake`, commit that, and build
all three files from a fresh clone of that commit:

- The zip for Windows, in the MINGW64 shell of MSYS2. The first option builds SDL3 from source, so that it needs no other
  library, and the last keeps your folders' names out of the program:

      cmake -S . -B build-release -G Ninja -DCMAKE_DISABLE_FIND_PACKAGE_SDL3=ON -DREFERENCE=OFF "-DCMAKE_C_FLAGS=-ffile-prefix-map=$PWD=."
      cmake --build build-release --target package

- The AppImage, on Ubuntu 22.04, with `packaging/linux/appimage.sh`.
- The Android app, always with the same key: see [android/README.md](../android/README.md).

The tag is `v` and the version, such as `v0.1`. The files' names must end in `-Windows-x64.zip`, `-Linux-x64.AppImage` and
`-Android.apk`, and the zip holds plain files with no folders, so that a later version can find and take them by itself.
`--is-version 0.1` ends with 0 if the program is that version. Don't replace a file later: put out a new version instead.

No release may hold a ROM, or the reference program in `reference/`.
