/**
 * Furnace Tracker - multi-system chiptune tracker
 * Copyright (C) 2021-2026 tildearrow and contributors
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program; if not, write to the Free Software Foundation, Inc.,
 * 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.
 */

// How the sound output keeps up: the sound thread adds to it on every buffer, and
// the watcher (src/gui/arcWatch.cpp) reads it. Times are in microseconds.

#ifndef _SOUND_TIMING_H
#define _SOUND_TIMING_H

#include <atomic>
#include <chrono>

struct DivSoundTiming {
  typedef std::chrono::steady_clock Clock;

  std::atomic<unsigned int> buffers{0}, late{0}; // late: took longer than the buffer plays
  std::atomic<unsigned int> lateEver{0}; // since Furnace started
  std::atomic<unsigned int> totalLoad{0}, worstLoad{0}; // per buffer, in thousandths of its time
  std::atomic<unsigned int> worstWait{0}; // for the song to be free, while something changed it
  std::atomic<unsigned int> worstGap{0}; // between two buffers

  // "working" is the part of it spent on making the sound; the rest was waiting.
  void add(Clock::time_point begin, Clock::time_point end, unsigned int working, double bufferTime) {
    const unsigned int took=since(begin,end);
    const unsigned int load=(bufferTime>0.0)?(unsigned int)(1000.0*took/bufferTime):0;
    const unsigned int gap=since(lastBegin,begin);
    lastBegin=begin;
    buffers++;
    totalLoad+=load;
    if (load>=1000) {
      late++;
      lateEver++;
    }
    raise(worstLoad,load);
    raise(worstWait,took>working?took-working:0);
    if (gap<longestGap) raise(worstGap,gap);
  }

  private:
    static const unsigned int longestGap=5000000; // longer: the sound was off
    Clock::time_point lastBegin;

    static unsigned int since(Clock::time_point from, Clock::time_point to) {
      return (unsigned int)std::chrono::duration_cast<std::chrono::microseconds>(to-from).count();
    }
    // the watcher sets it back to 0 in between, which at worst loses one value
    static void raise(std::atomic<unsigned int>& worst, unsigned int value) {
      if (value>worst) worst=value;
    }
};

#endif
