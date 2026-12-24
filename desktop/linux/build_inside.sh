#!/bin/sh
# The build itself, run inside an Ubuntu 20.04 environment (glibc 2.31, so the result runs on
# SteamOS and any newer Linux): the distrobox on the Steam Deck (desktop/build_deck.sh) or
# Docker (desktop/build_linux.sh). SRC is the project, WORK the build folder, OUT where the
# AppImage goes. STAGES picks the parts (deps engine inno launcher); APPIMAGE=1 also packs the
# AppImage (desktop/linux/appdir.sh).
set -e
: "${SRC:?}" "${WORK:?}" "${OUT:?}"
export SRC WORK OUT
VERSION=${VERSION:-2.5.0}
export VERSION
STAGES=${STAGES:-deps engine inno launcher}
mkdir -p "$WORK" "$OUT"
J=$(nproc)
D=$WORK/deps
has() { case " $STAGES " in *" $1 "*) return 0;; esac; return 1; }

# SDL2 (the game's, with desktop/patches applied: the Steam Deck's trackpads and its gyro kept
# on) and OpenAL Soft, as shared libraries that go into the AppImage. Rebuilt incrementally each
# time. SDL2 is patched in a copy in WORK: src/SDL2-2.32.8 stays as released (the Android build
# uses it too).
if has deps; then
  rsync -a --delete "$SRC/src/SDL2-2.32.8/" "$WORK/sdl2-src/"
  for p in "$SRC"/desktop/patches/sdl2-*.patch; do
    patch -d "$WORK/sdl2-src" -p1 --forward --quiet < "$p"
  done
  cmake -S "$WORK/sdl2-src" -B "$WORK/sdl2" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="$D" -DSDL_STATIC=OFF -DSDL_TEST=OFF
  cmake --build "$WORK/sdl2" --target install
  cmake -S "$SRC/src/openal-soft-1.24.3" -B "$WORK/openal" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="$D" -DALSOFT_UTILS=OFF -DALSOFT_EXAMPLES=OFF -DALSOFT_TESTS=OFF \
    -DALSOFT_INSTALL_CONFIG=OFF -DALSOFT_INSTALL_HRTF_DATA=OFF -DALSOFT_INSTALL_AMBDEC_PRESETS=OFF
  cmake --build "$WORK/openal" --target install
fi

# The game, with the Android controller code (RP_PAD). Its libraries are found next to it
# ($ORIGIN), where the AppImage puts SDL2 and OpenAL.
if has engine; then
  cmake -S "$SRC/src/openmohaa" -B "$WORK/engine" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_PREFIX_PATH="$D" -DCMAKE_INSTALL_PREFIX="$WORK/engine-install" \
    -DCMAKE_INSTALL_RPATH='$ORIGIN' -DCMAKE_BUILD_WITH_INSTALL_RPATH=ON \
    -DBUILD_SERVER=OFF -DBUILD_GAME_QVMS=OFF -DUSE_HTTP=OFF -DRP_PAD_SOURCE="$SRC/native/android_input.cpp"
  cmake --build "$WORK/engine" -j"$J"
  cmake --install "$WORK/engine" >/dev/null
fi

# innoextract, for installing from the GOG installer (Boost, liblzma and bzip2 linked in).
if has inno && [ ! -x "$WORK/innoextract/innoextract" ]; then
  rm -rf "$WORK/innoextract"
  cmake -S "$SRC/build-tools-src/innoextract-1.9" -B "$WORK/innoextract" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release -DUSE_STATIC_LIBS=ON -DWITH_CONV=builtin -DUSE_LTO=OFF \
    -DCMAKE_CXX_STANDARD_LIBRARIES="-l:libbz2.a -l:libz.a"
  cmake --build "$WORK/innoextract" -j"$J"
  strip "$WORK/innoextract/innoextract"
fi

# The launcher (SDL3, downloaded and linked statically).
if has launcher; then
  cmake -S "$SRC/desktop" -B "$WORK/launcher" -G Ninja -DCMAKE_BUILD_TYPE=Release -DFETCHCONTENT_QUIET=ON \
    -DFETCHCONTENT_BASE_DIR="$WORK/fetch" -DMOHAA_VERSION="$VERSION"
  cmake --build "$WORK/launcher" -j"$J"
fi

[ "${APPIMAGE:-0}" = 1 ] || exit 0
sh "$SRC/desktop/linux/appdir.sh"
