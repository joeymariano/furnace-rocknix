#!/usr/bin/env python3
"""pad.py - presses the ARC-D's buttons and takes pictures, for testing. Runs on the ARC-D.

usage: pad.py step...   (press.sh runs it from the computer)

  U D L R              tap the D-pad
  A B C X Y Z START L2 R2   tap a button
  +B  -B               hold a button down, let it go (+B -B +B -B is a double tap)
  hold:R:3             hold the D-pad to the right for 3 seconds
  wait:0.5             wait
  repeat:40:L,R        those steps, over and over for 40 seconds
  name.png             picture of the screen, in /tmp
"""

import re
import struct
import subprocess
import sys
import time

# as the ARC-D's pad arrives (gamepad.cpp): C and Z are the stick clicks
BUTTONS = {"A": 0x130, "B": 0x131, "X": 0x134, "Y": 0x133, "START": 0x13b, "Z": 0x13d, "C": 0x13e}
DPAD = {"L": (16, -1), "R": (16, 1), "U": (17, -1), "D": (17, 1)}  # axis, direction
TRIGGERS = {"L2": 2, "R2": 5}  # axis
KEY, AXIS = 1, 3


def find_pad():
    """The number changes: ROCKNIX makes the gamepad anew at every start."""
    for device in open("/proc/bus/input/devices").read().split("\n\n"):
        if 'Wireless Controller"' in device:
            return "/dev/input/" + re.search(r"event\d+", device).group()
    sys.exit("no gamepad found")


class Pad:
    def __init__(self):
        self.device = open(find_pad(), "wb", buffering=0)

    def send(self, kind, code, value):
        event = struct.pack("llHHi", 0, 0, kind, code, value)
        end_of_event = struct.pack("llHHi", 0, 0, 0, 0, 0)
        self.device.write(event + end_of_event)
        time.sleep(0.09)  # longer than a screen update, or Furnace misses it

    def tap(self, kind, code, value, seconds=0.0):
        self.send(kind, code, value)
        time.sleep(seconds)
        self.send(kind, code, 0)
        time.sleep(0.2)

    def do(self, step):
        if step.endswith(".png"):
            time.sleep(0.3)  # let the screen catch up
            subprocess.run(["grim", "/tmp/" + step], check=True)
        elif step.startswith("wait:"):
            time.sleep(float(step[5:]))
        elif step.startswith("hold:"):
            _, direction, seconds = step.split(":")
            self.tap(AXIS, *DPAD[direction], seconds=float(seconds))
        elif step.startswith("repeat:"):
            _, seconds, steps = step.split(":", 2)
            end = time.monotonic() + float(seconds)
            while time.monotonic() < end:
                for i in steps.split(","):
                    self.do(i)
        elif step in DPAD:
            self.tap(AXIS, *DPAD[step])
        elif step in TRIGGERS:
            self.tap(AXIS, TRIGGERS[step], 255)
        elif step[0] in "+-":
            self.send(KEY, BUTTONS[step[1:]], int(step[0] == "+"))
        else:
            self.tap(KEY, BUTTONS[step], 1)


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    pad = Pad()
    for step in sys.argv[1:]:
        pad.do(step)
