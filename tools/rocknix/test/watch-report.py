#!/usr/bin/env python3
"""watch-report.py - what the ARC-D's sound log says.

usage: tools/rocknix/test/watch-report.py watch.csv
       ssh root@<address> cat .config/furnace/watch.csv | tools/rocknix/test/watch-report.py -

Furnace writes a line a second while it's in use (src/gui/arcWatch.cpp):
load/worst: how much of the time for a buffer the sound took, in % (over 100: it broke up)
wait: the longest the sound waited for a change to the song, ms; gap: between buffers, ms
frame: the slowest screen update, ms; cpu/furnace: % of all four cores
"""

import collections
import csv
import sys

COLUMNS = ["load", "worst", "wait", "gap", "frame", "cpu", "furnace", "temp"]


def read(file):
    lines = csv.DictReader(line.replace("\0", "") for line in file)
    # every start of Furnace writes the headings again; a power cut can halve a line
    return [i for i in lines if i["time"] != "time" and i["buffer"] and i["buffer"].isdigit()]


def summary(name, lines):
    late = [i for i in lines if int(i["late"])]
    text = f"{name}: {len(lines)} s, broke up in {len(late)} s"
    for column in COLUMNS:
        values = [float(i[column]) for i in lines]
        text += f"\n    {column:8} average {sum(values) / len(values):6.1f}   highest {max(values):6.1f}"
    print(text)


def grouped(lines, key):
    groups = collections.defaultdict(list)
    for i in lines:
        groups[key(i)].append(i)
    return sorted(groups.items())


def main():
    file = sys.stdin if sys.argv[1:] == ["-"] else open(sys.argv[1], newline="")
    lines = read(file)
    if not lines:
        sys.exit("nothing in it yet")

    for name, group in grouped(lines, lambda i: f"{i['chip']}, buffer {i['buffer']}, bluetooth {'on' if i['bluetooth'] == '1' else 'off'}"):
        summary(name, group)

    late = [i for i in lines if int(i["late"])]
    print("\nwhere it broke up:")
    for name, group in grouped(late, lambda i: i["page"]):
        print(f"  {name}: {len(group)} s")
    print("\nthe last 20 of them:")
    for i in late[-20:]:
        print("  " + "  ".join(f"{key} {i[key]}" for key in
              ["time", "page", "buttons", "worst", "wait", "gap", "cpu", "mhz", "temp", "bluetooth", "backup", "song"]))


if __name__ == "__main__":
    main()
