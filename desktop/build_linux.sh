#!/bin/sh
# Builds OpenMoHAA for the Steam Deck (Linux x86_64) in Docker (desktop/linux/Dockerfile): the
# game (src/openmohaa, branch rp6-android), SDL2, OpenAL Soft, innoextract (for installing from
# the GOG installer) and the launcher (desktop/). Builds are kept in build-linux/ so the next run
# only rebuilds what changed. (The source is mounted writable: the engine generates its script
# parser into its own tree, as the Android build does.) With APPIMAGE=1 it also packs the AppImage into dist/.
#
#   desktop/build_linux.sh [version]
#
# On a Mac this needs Docker (Colima, COLIMA_HOME=~/.colima-ssd); x86_64 runs through Rosetta.
set -e
VERSION=${1:-1.0.0}
ROOT=$(cd "$(dirname "$0")/.." && pwd)
export COLIMA_HOME=${COLIMA_HOME:-$HOME/.colima-ssd}
mkdir -p "$ROOT/build-linux" "$ROOT/dist"
docker build --platform linux/amd64 -t mohaa-deck:x86_64 "$ROOT/desktop/linux" >/dev/null
docker run --rm --platform linux/amd64 -v "$ROOT":/src -v "$ROOT/build-linux":/work \
  -v "$ROOT/dist":/out -e SRC=/src -e WORK=/work -e OUT=/out -e VERSION=$VERSION -e APPIMAGE=${APPIMAGE:-0} \
  -e STAGES="${STAGES:-deps engine inno launcher}" mohaa-deck:x86_64 sh /src/desktop/linux/build_inside.sh
