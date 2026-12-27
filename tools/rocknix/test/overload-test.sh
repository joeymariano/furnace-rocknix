#!/usr/bin/env bash
# overload-test.sh - can the ARC-D keep up while a song plays and an instrument is
# edited without a pause? Shows what the sound log (src/gui/arcWatch.cpp) says.
#
# Before: open a TEST song on the ARC-D (this changes an instrument), start it, go to
# INSTR and put the cursor on a value. OPTIONS > SOUND LOG has to be on. Once for each
# FM CHIP, and with Bluetooth on and off, tells the most.
#
# usage: ARC_HOST=root@<address> tools/rocknix/test/overload-test.sh [seconds, 40 if left out]

set -euo pipefail

: "${ARC_HOST:?set ARC_HOST, for example ARC_HOST=root@192.168.1.50}"
SECONDS_LONG="${1:-40}"
HERE="$(cd "$(dirname "$0")" && pwd)"
LOG=/storage/.config/furnace/watch.csv

before=$(ssh "$ARC_HOST" "wc -l < $LOG")
"$HERE/press.sh" +B "repeat:$SECONDS_LONG:R,R,U,L,L,D" -B
{
  ssh "$ARC_HOST" "head -n 1 $LOG; tail -n +$((before + 1)) $LOG"
} | python3 "$HERE/watch-report.py" -
