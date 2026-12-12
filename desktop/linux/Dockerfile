# Build environment for the Steam Deck / Linux AppImage: Ubuntu 20.04, so the result runs on
# any distribution with glibc 2.31 or newer (SteamOS included). SDL2 (the game) and SDL3 (the
# launcher) are built from source; X11, Wayland, PulseAudio, PipeWire and ALSA are loaded at
# run time, so only their headers are needed here. Boost, liblzma and bzip2 are linked into
# innoextract statically.
FROM ubuntu:20.04
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
      build-essential gcc-10 g++-10 ninja-build pkg-config python3-pip git ca-certificates curl file \
      bison flex zlib1g-dev \
      libboost-iostreams-dev libboost-filesystem-dev libboost-date-time-dev libboost-system-dev \
      libboost-program-options-dev liblzma-dev libbz2-dev \
      libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxi-dev libxss-dev libxfixes-dev libxtst-dev \
      libxkbcommon-dev libwayland-dev wayland-protocols libegl1-mesa-dev libgl1-mesa-dev libgles2-mesa-dev \
      libdrm-dev libgbm-dev libpulse-dev libasound2-dev libdbus-1-dev libudev-dev libibus-1.0-dev \
      desktop-file-utils libfuse2 \
  && rm -rf /var/lib/apt/lists/* \
  && update-alternatives --install /usr/bin/gcc gcc /usr/bin/gcc-10 100 \
  && update-alternatives --install /usr/bin/g++ g++ /usr/bin/g++-10 100 \
  && pip3 install --no-cache-dir "cmake>=3.25,<4"
