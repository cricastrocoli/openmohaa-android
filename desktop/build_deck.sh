#!/bin/sh
# Builds the Steam Deck AppImage on the Deck itself, in an Ubuntu 20.04 distrobox (mohaa-build),
# natively (no emulation): sends the sources with rsync, builds there and brings the AppImage
# back to dist/.
#
#   desktop/build_deck.sh [version]        (STAGES=..., APPIMAGE=0 as in build_inside.sh)
#
# DECK is the ssh host (default: deck). The box is made once with:
#   distrobox create --name mohaa-build --image docker.io/library/ubuntu:20.04
set -e
VERSION=${1:-2.5.0}
DECK=${DECK:-deck}
ROOT=$(cd "$(dirname "$0")/.." && pwd)
R=mohaa-build   # on the Deck: ~/mohaa-build/src (sources), work (builds), out (AppImage)
ssh "$DECK" "mkdir -p $R/src/src $R/src/build-tools-src $R/work $R/out"
rsync -a --delete --exclude .git --exclude 'code/parser/generated' "$ROOT/src/openmohaa" "$ROOT/src/SDL2-2.32.8" \
  "$ROOT/src/openal-soft-1.24.3" "$DECK:$R/src/src/"
rsync -a --delete "$ROOT/build-tools-src/innoextract-1.9" "$DECK:$R/src/build-tools-src/"
rsync -a --delete "$ROOT/native" "$ROOT/desktop" "$DECK:$R/src/"
ssh "$DECK" "distrobox enter mohaa-build -- sh -c 'sh \$HOME/$R/src/desktop/linux/setup_box.sh >/dev/null && \
  SRC=\$HOME/$R/src WORK=\$HOME/$R/work OUT=\$HOME/$R/out VERSION=$VERSION APPIMAGE=${APPIMAGE:-1} \
  STAGES=\"${STAGES:-deps engine inno launcher}\" sh \$HOME/$R/src/desktop/linux/build_inside.sh'"
mkdir -p "$ROOT/dist"
[ "${APPIMAGE:-1}" = 1 ] && rsync -a "$DECK:$R/out/OpenMoHAA-$VERSION-x86_64.AppImage" "$ROOT/dist/"
echo done
