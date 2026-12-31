# The Android version

It needs JDK 17 or later and, from the Android SDK, platform 35, build tools 35, CMake and NDK 28.2.13676358.
`ANDROID_HOME` names the SDK's folder. In this folder:

    ./gradlew assembleRelease

The app is then `app/build/outputs/apk/release/app-release.apk`. The first build fetches SDL, in the release that
`CMakeLists.txt` names; `-PsdlDir=FOLDER` uses a copy you have. `-Pabis=x86_64` builds for the emulator.

It is played with a controller or a keyboard; there are no touch controls yet. No ROM goes into the app: the player
chooses the file on the phone. Android's backup keeps the saved games and leaves the app's copy of the ROM out.

## Signing

Android only updates an app that has the same key, and removing the app deletes the saved games. So every release has
the same one. It comes from the environment: `SOJOURN_KEYSTORE` (the file), `SOJOURN_KEYSTORE_PASSWORD`,
`SOJOURN_KEY_ALIAS` and, if it differs, `SOJOURN_KEY_PASSWORD`. Without them the app is signed with your PC's debug key,
which is enough to try it. Keys never go into the repository.
