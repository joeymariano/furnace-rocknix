#!/usr/bin/env bash
# build.sh - build Furnace for ROCKNIX (Anbernic RG ARC-D) on this computer.
# ROCKNIX has no compiler, so this builds in a Linux container instead.
#
# needs: docker running (on a Mac: colima, with this folder mounted writable)
# result: build-rocknix/furnace
#
# env overrides: JOBS (default 3: more can run out of memory)

set -euo pipefail

JOBS="${JOBS:-3}"
IMAGE=furnace-rocknix-build
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
mkdir -p "$ROOT/build-rocknix"

docker build --platform linux/arm64 -t "$IMAGE" "$HERE"

# The build files live in a docker volume: much faster than the shared folder.
docker run --rm --platform linux/arm64 \
  -v "$ROOT:/src:ro" -v "$ROOT/build-rocknix:/out" \
  -v furnace-rocknix-trixie:/work -e CCACHE_DIR=/work/ccache \
  "$IMAGE" bash -euc '
    # SDL2 comes from ROCKNIX itself, which knows its own screen and buttons
    cmake -S /src -B /work/build -DCMAKE_BUILD_TYPE=Release \
      -DSYSTEM_SDL2=ON -DUSE_GLES=ON -DWITH_RENDER_OPENGL1=OFF -DPOCKETTERM=ON -DARCD=ON \
      -DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache
    make -C /work/build -j"$1" furnace
    strip -o /out/furnace /work/build/furnace
  ' _ "$JOBS"
echo "built: $ROOT/build-rocknix/furnace"
