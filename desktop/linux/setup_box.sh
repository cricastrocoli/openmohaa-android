#!/bin/sh
# Installs the build tools in the Ubuntu 20.04 distrobox on the Steam Deck (the same packages as
# desktop/linux/Dockerfile). Runs inside the box, where sudo needs no password; nothing changes
# on SteamOS itself.
set -e
[ -f "$HOME/.cache/mohaa-build-box.done" ] && exit 0
export DEBIAN_FRONTEND=noninteractive
sudo -E apt-get update
sudo -E apt-get install -y --no-install-recommends \
  build-essential gcc-10 g++-10 ninja-build pkg-config python3-pip git ca-certificates curl file rsync patch \
  bison flex zlib1g-dev \
  libboost-iostreams-dev libboost-filesystem-dev libboost-date-time-dev libboost-system-dev \
  libboost-program-options-dev liblzma-dev libbz2-dev \
  libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxi-dev libxss-dev libxfixes-dev libxtst-dev \
  libxkbcommon-dev libwayland-dev wayland-protocols libegl1-mesa-dev libgl1-mesa-dev libgles2-mesa-dev \
  libdrm-dev libgbm-dev libpulse-dev libasound2-dev libdbus-1-dev libudev-dev libibus-1.0-dev \
  desktop-file-utils libfuse2
sudo update-alternatives --install /usr/bin/gcc gcc /usr/bin/gcc-10 100
sudo update-alternatives --install /usr/bin/g++ g++ /usr/bin/g++-10 100
sudo pip3 install --no-cache-dir "cmake>=3.25,<4"
mkdir -p "$HOME/.cache" && touch "$HOME/.cache/mohaa-build-box.done"
