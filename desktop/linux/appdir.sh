#!/bin/sh
# Packs the AppImage from the builds in WORK (see build_inside.sh) into
# OUT/OpenMoHAA-<version>-x86_64.AppImage. The program it opens is the launcher; the game, its
# modules, SDL2 and OpenAL sit in usr/lib/openmohaa (the game finds them through $ORIGIN).
# Everything else (OpenGL, X11/Wayland, audio, libstdc++) comes from the system: an older
# libstdc++ bundled here would break the Deck's Mesa drivers.
set -e
: "${SRC:?}" "${WORK:?}" "${OUT:?}"
VERSION=${VERSION:-2.5.0}
APP=$WORK/AppDir
rm -rf "$APP"
mkdir -p "$APP/usr/bin" "$APP/usr/lib/openmohaa" "$APP/usr/share/openmohaa/steam" \
  "$APP/usr/share/applications" "$APP/usr/share/icons/hicolor/256x256/apps"
cp "$WORK/launcher/openmohaa-launcher" "$APP/usr/bin/"
strip "$APP/usr/bin/openmohaa-launcher"
cp "$WORK/innoextract/innoextract" "$APP/usr/bin/"
E=$WORK/engine-install/lib/openmohaa
cp "$E/openmohaa" "$E/cgame.so" "$E/game.so" "$E/renderer_opengl1.so" "$APP/usr/lib/openmohaa/"
strip "$APP/usr/lib/openmohaa/"*
cp -L "$WORK/deps/lib/libSDL2-2.0.so.0" "$WORK/deps/lib/libopenal.so.1" "$APP/usr/lib/openmohaa/"
cp "$SRC/desktop/assets/steam/"*.png "$APP/usr/share/openmohaa/steam/"
cp "$SRC/desktop/assets/steam/icon.png" "$APP/usr/share/icons/hicolor/256x256/apps/openmohaa.png"
cp "$SRC/desktop/assets/steam/icon.png" "$APP/openmohaa.png"
cp "$APP/openmohaa.png" "$APP/.DirIcon"
cat > "$APP/openmohaa.desktop" <<DESK
[Desktop Entry]
Type=Application
Name=OpenMoHAA
Comment=Medal of Honor: Allied Assault, Spearhead and Breakthrough with your own game files
Exec=openmohaa-launcher
Icon=openmohaa
Categories=Game;
Terminal=false
X-AppImage-Version=$VERSION
DESK
cp "$APP/openmohaa.desktop" "$APP/usr/share/applications/"
cat > "$APP/AppRun" <<'RUN'
#!/bin/sh
HERE=$(dirname "$(readlink -f "$0")")
exec "$HERE/usr/bin/openmohaa-launcher" "$@"
RUN
chmod +x "$APP/AppRun"
# appimagetool, kept between builds.
T=$WORK/tools/appimagetool-x86_64.AppImage
if [ ! -x "$T" ]; then
  mkdir -p "$WORK/tools"
  curl -fsSL -o "$T" https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-x86_64.AppImage
  chmod +x "$T"
fi
ARCH=x86_64 APPIMAGE_EXTRACT_AND_RUN=1 "$T" --no-appstream "$APP" "$OUT/OpenMoHAA-$VERSION-x86_64.AppImage"
ls -la "$OUT/OpenMoHAA-$VERSION-x86_64.AppImage"
