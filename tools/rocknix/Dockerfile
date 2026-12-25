# Build environment for ROCKNIX handhelds (64-bit ARM Linux).
# Debian 13: Debian 12's SDL2 is too old for Furnace (it needs 2.28 or newer).
# Its glibc must not be newer than the one in ROCKNIX.
FROM debian:trixie
RUN apt-get update && apt-get install -y --no-install-recommends \
  build-essential ccache cmake git pkg-config python3 gettext \
  libsdl2-dev libgles2-mesa-dev libegl1-mesa-dev libasound2-dev \
  && rm -rf /var/lib/apt/lists/*
