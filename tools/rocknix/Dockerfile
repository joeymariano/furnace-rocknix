# Build environment for ROCKNIX handhelds (64-bit ARM Linux).
# Debian 12 on purpose: its older glibc makes a program that also runs on
# ROCKNIX's newer one.
FROM debian:bookworm
RUN apt-get update && apt-get install -y --no-install-recommends \
  build-essential ccache cmake git pkg-config python3 gettext \
  libsdl2-dev libgles2-mesa-dev libegl1-mesa-dev libasound2-dev \
  && rm -rf /var/lib/apt/lists/*
