#!/bin/bash
# RetroStone Arcade and RetroStone Board: builds the Android apps in one command (WSL / Linux).
#
#   apps/android/build.sh [free|full|board|boardfree] [--release]
#     free (the default)   RetroStone Arcade Free (apps/android/app.conf): dist/android/RetroStoneArcadeFree-debug.apk
#     full                 RetroStone Arcade, the paid app (apps/android/app-full.conf): dist/android/RetroStoneArcade-debug.apk
#     board                RetroStone Board, the board games (apps/android/app-board.conf): dist/android/RetroStoneBoard-debug.apk
#     boardfree            RetroStone Board Free, its free edition (apps/android/app-boardfree.conf: FREE_GAMES, FREE_LEVELS):
#                          dist/android/RetroStoneBoardFree-debug.apk
#     newgames             the new games alone, numbered, to try them (apps/android/app-newgames.conf)
#                          (any other name: apps/android/app-<name>.conf)
#     --release            also <EXE_NAME>-release.aab (Google Play) and <EXE_NAME>-release.apk (sideloading), signed with
#                          YOUR upload key: ~/.retrostone-keys/arcade.properties (apps/android/make-keystore.sh makes it;
#                          RSA_SIGNING=<file> to use another). Without that file --release stops: no unsigned release.
#
# Needs the toolchain once: apps/android/setup-toolchain.sh. The app's name, package id, version and games: its .conf.
# Steps:
#   1. SDL2's source release (tools/fetch_sdl2_src.sh) and libSDL2.so for each ABI (ndk-build, build/android/sdl2)
#   2. libmain.so for each ABI, by the .conf's NATIVE. launcher (the default, the Arcade apps): the launcher, the games
#      as modules, the SDK (apps/launcher/bundle.mk CONF=<the .conf>); boardgames: RetroStone Board
#      (make -f apps/boardgames/Makefile android ABI=<abi> CONF=<the .conf>: the edition, tools/gen_edition.py)
#   3. the icons (apps/android/tools/make_icon.py), then Gradle (the APK, the AAB), then checks (ABIs, alignment,
#      the signature of the release files)
# Everything goes to build/android/<profile>/ (SDL2: build/android/sdl2) and dist/android/. The root Makefile's
# builds are only used for the Arcade games' generated assets, under the lock /tmp/rsvc-build.lock.
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
set -euo pipefail

HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../.." && pwd)
SDK_ROOT=${ANDROID_APP_SDK:-$HOME/android-app-sdk}
SDL_V=2.32.10
RELEASE=0
PROFILE=free
for a in "$@"; do
    case "$a" in
    --release) RELEASE=1 ;;
    [a-z]*) PROFILE=$a ;;
    *) echo "usage: $0 [free|full|board|boardfree] [--release]" >&2; exit 2 ;;
    esac
done
CONF="$HERE/app.conf"
[ "$PROFILE" != free ] && CONF="$HERE/app-$PROFILE.conf"
[ -f "$CONF" ] || { echo "no app $PROFILE: $CONF is missing (usage: $0 [free|full|board|boardfree] [--release])" >&2; exit 2; }
SIGNING=${RSA_SIGNING:-$HOME/.retrostone-keys/arcade.properties}

if [ ! -f "$SDK_ROOT/env.sh" ]; then
    echo "The Android toolchain is missing: run apps/android/setup-toolchain.sh first." >&2
    exit 1
fi
if [ "$RELEASE" = 1 ] && [ ! -f "$SIGNING" ]; then
    echo "--release needs your upload key's properties file: $SIGNING" >&2
    echo "Create the key once with apps/android/make-keystore.sh (apps/android/README.md, \"Publishing\")." >&2
    exit 1
fi
. "$SDK_ROOT/env.sh"
cd "$REPO"
conf() { sed -n "s/^$1=//p" "$CONF"; }
NAME=$(conf EXE_NAME)
NATIVE=$(conf NATIVE); NATIVE=${NATIVE:-launcher}
TAG=$([ "$PROFILE" = free ] && echo "" || echo "-$PROFILE")
OUT=build/android/$PROFILE
JOBS=${JOBS:-$(nproc 2>/dev/null || echo 4)}
ABIS=${ABIS:-$(conf ABIS)}                   # (ABIS=x86_64 in the environment: an emulator build)
ABIS=${ABIS:-arm64-v8a armeabi-v7a x86_64}
say() { printf '\n== %s\n' "$*"; }
mkdir -p "$OUT" dist/android
rm -rf "$OUT/jniLibs"                        # (another build's ABIs)

# ---- 1. SDL2 ----------------------------------------------------------------------------------------------------------
sh tools/fetch_sdl2_src.sh build/deps
SDL=build/deps/src/SDL2-$SDL_V
OUT_SDL=build/android/sdl2
STAMP="$OUT_SDL/built-$SDL_V-api24-$(echo $ABIS | tr ' ' '_')"   # api24: the apps' minSdk (app/build.gradle)
if [ ! -f "$STAMP" ]; then
    say "SDL2 $SDL_V for $ABIS (ndk-build)"
    mkdir -p "$OUT_SDL"
    "$ANDROID_NDK_HOME/ndk-build" -j"$JOBS" NDK_PROJECT_PATH=null APP_BUILD_SCRIPT="$SDL/Android.mk" \
        APP_MODULES=SDL2 APP_ABI="$ABIS" APP_PLATFORM=android-24 APP_STL=c++_static \
        APP_SUPPORT_FLEXIBLE_PAGE_SIZES=true NDK_OUT="$OUT_SDL/obj" NDK_LIBS_OUT="$OUT_SDL/libs" > "$OUT_SDL.log" 2>&1 \
        || { tail -30 "$OUT_SDL.log"; exit 1; }
    touch "$STAMP"
fi

# ---- 2. libmain.so ------------------------------------------------------------------------------------------------------
SKIP=                                       # the games' assets: copied once (the first ABI), shared by the others
for abi in $ABIS; do
    say "libmain.so ($PROFILE, $abi)"
    if [ "$NATIVE" = boardgames ]; then     # RetroStone Board: apps/boardgames, built in build/android/<profile>/native
        make --no-print-directory -f apps/boardgames/Makefile -j"$JOBS" android ABI=$abi B="$OUT/native" CONF="$CONF" \
            NDK="$ANDROID_NDK_HOME" ART_FILES=1 > "$OUT/libmain-$abi.log" 2>&1 \
            || { grep -E "error|Error" "$OUT/libmain-$abi.log" | head -30; exit 1; }
        LIBMAIN=$OUT/native/android-$abi/libmain.so
    else
        make --no-print-directory -f apps/launcher/bundle.mk -j"$JOBS" CONF="$CONF" PLATFORM=android-$abi $SKIP \
            NDK="$ANDROID_NDK_HOME" > "$OUT/libmain-$abi.log" 2>&1 \
            || { grep -E "error|Error" "$OUT/libmain-$abi.log" | head -30; exit 1; }
        SKIP=SKIP_ASSETS=1
        LIBMAIN=build/bundle/android-$abi$TAG/libmain.so
    fi
    mkdir -p "$OUT/jniLibs/$abi"
    cp "$OUT_SDL/libs/$abi/libSDL2.so" "$LIBMAIN" "$OUT/jniLibs/$abi/"
done
# the board games' pictures (ART_FILES=1): once in the APK's assets, read by cards_jpeg_bytes, not in each libmain.so
rm -rf "$OUT/assets"
if [ "$NATIVE" = boardgames ] && [ -z "$(conf NUMBERS)" ]; then   # (a numbered edition: neither tarot nor jigsaw)
    mkdir -p "$OUT/assets/art"
    cp -r apps/boardgames/art/tarot apps/boardgames/art/jigsaw "$OUT/assets/art/"
fi

# ---- 3. icons, Gradle, checks ----------------------------------------------------------------------------------------------
say "icons"
ART=()
if [ "$(conf ICON_STYLE)" = board ] || [ "$(conf ICON_STYLE)" = retrostone ] || [ "$(conf ICON_STYLE)" = newgames ]; then   # the app's own pictures, drawn by its code (apps/boardgames/android/icon_art.c)
    make --no-print-directory -f apps/boardgames/Makefile icon-art B="$OUT/native" CONF="$CONF" ICON_DIR="$OUT/icon-art" \
        > "$OUT/icon-art.log" 2>&1 || { tail -20 "$OUT/icon-art.log"; exit 1; }
    ART=(--art "$OUT/icon-art")
fi
python3 apps/android/tools/make_icon.py --conf "$CONF" --res "$OUT/res" --store "dist/android/$NAME-icon-512.png" \
    "${ART[@]}"

TASKS=assembleDebug
[ "$RELEASE" = 1 ] && TASKS="assembleDebug assembleRelease bundleRelease"
say "Gradle ($PROFILE): $TASKS"
# a debug APK is patched in place by Gradle, the old entries' room left as gaps (40 MB and more): written anew each time
rm -f "$OUT/gradle/app/outputs/apk/debug/app-debug.apk"
( cd "$HERE" && RSA_CONF="$CONF" RSA_OUT="$REPO/$OUT" RSA_SIGNING="$SIGNING" \
    ./gradlew --no-daemon --quiet --project-cache-dir "$REPO/build/android/gradle-cache" $TASKS ) \
    > "$OUT/gradle.log" 2>&1 || { tail -40 "$OUT/gradle.log"; exit 1; }
G=$OUT/gradle/app/outputs
cp "$G/apk/debug/app-debug.apk" "dist/android/$NAME-debug.apk"
if [ "$RELEASE" = 1 ]; then
    cp "$G/bundle/release/app-release.aab" "dist/android/$NAME-release.aab"
    cp "$G/apk/release/app-release.apk" "dist/android/$NAME-release.apk"
fi

say "the APK"
APK="dist/android/$NAME-debug.apk"
BT="$ANDROID_HOME/build-tools/$(ls "$ANDROID_HOME/build-tools" | sort -V | tail -1)"
"$BT/aapt2" dump badging "$APK" | grep -E "^(package|minSdkVersion|targetSdkVersion|application-label:|native-code)" || true
unzip -l "$APK" | awk '/lib\// {printf "  %-40s %9d bytes\n", $4, $1}'
"$BT/zipalign" -c -P 16 4 "$APK" > /dev/null && echo "  zip alignment: ok (16 KB pages)" || echo "  zip alignment: NOT 16 KB"
ls -l "$APK" | awk '{printf "  %s: %.1f MB\n", $9, $5 / 1048576}'
if [ "$RELEASE" = 1 ]; then
    say "the release files (signed with the key of $SIGNING)"
    R="dist/android/$NAME-release"
    "$BT/apksigner" verify --print-certs "$R.apk" | grep -E "Signer #1 certificate (DN|SHA-256)" \
        || { echo "the release APK is not signed" >&2; exit 1; }
    "$BT/zipalign" -c -P 16 4 "$R.apk" > /dev/null && echo "  zip alignment: ok (16 KB pages)"
    jarsigner -verify "$R.aab" 2>&1 | grep -q "^jar verified" && echo "  $R.aab: signed (jarsigner -verify: jar verified)" \
        || { echo "the AAB is not signed" >&2; exit 1; }
    ls -l "$R.aab" "$R.apk" | awk '{printf "  %s: %.1f MB\n", $9, $5 / 1048576}'
fi
echo
echo "Install on a phone: adb install -r $APK   (or copy the file to the phone: apps/android/README.md)"
