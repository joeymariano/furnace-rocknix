#!/bin/bash
# Starts ChipNomad (chipnomad.org) without PortMaster, which its own script needs.
# ChipNomad reads a keyboard; gptokeyb turns the buttons into its keys.
cd /storage/roms/ports/chipnomad || exit 1
. /etc/profile

gptokeyb chipnomad.aarch64 -c arcd.gptk >/dev/null 2>&1 &
buttons=$!
./chipnomad.aarch64 > log.txt 2>&1
kill "$buttons" 2>/dev/null
