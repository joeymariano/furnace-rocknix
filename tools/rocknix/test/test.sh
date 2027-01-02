#!/usr/bin/env bash
# test.sh - runs the test suite on this computer: Furnace on a pretend screen, with pretend
# buttons. Silent, and nothing of it touches the ARC-D or anyone's songs.
#
# usage: tools/rocknix/test/test.sh [what]
#   test.sh                 everything
#   test.sh test_song.py    one page
#   test.sh -k rename       every test with "rename" in its name
# Run build.sh first. Pictures of failed tests end up in build-rocknix/failed-tests.
#
# env overrides:
#   JOBS (default 4): how many tests run at the same time
#   PROGRAM (default build-rocknix/furnace): test another build, from this folder. An older
#     one shows whether a new test would have caught the problem

set -euo pipefail

JOBS="${JOBS:-4}"
PROGRAM="${PROGRAM:-build-rocknix/furnace}"
IMAGE=furnace-rocknix-test
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../../.." && pwd)"
PICTURES="$ROOT/build-rocknix/failed-tests"
rm -rf "$PICTURES"  # from the last time
mkdir -p "$PICTURES"

docker build -q --platform linux/arm64 -t "$IMAGE" "$HERE/suite" >/dev/null
docker run --rm --init --platform linux/arm64 --shm-size=256m \
  -v "$ROOT:/src:ro" -v "$PICTURES:/out" -w /src/tools/rocknix/test/suite \
  -e PYTHONDONTWRITEBYTECODE=1 -e ARC_PROGRAM="/src/$PROGRAM" \
  "$IMAGE" python3 -m pytest -q -p no:cacheprovider -n "$JOBS" --dist worksteal --durations=5 "$@"
