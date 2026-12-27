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

// The watcher: writes once a second how well Furnace keeps up, for finding out later
// why the sound crackled. OPTIONS switches it. Read it with
// tools/rocknix/test/watch-report.py.
//
// It has its own thread, so it also sees when the screen or the sound gets stuck.

#ifndef _ARC_WATCH_H
#define _ARC_WATCH_H

#include "../engine/soundTiming.h"
#include "../ta-utils.h"
#include <condition_variable>
#include <mutex>
#include <thread>

// What Furnace is doing, told once per frame.
struct ArcWatchState {
  String page, song, fmChip;
  unsigned int buttons=0; // one bit each, as in SDL
  bool playing=false, backup=false;
  int bufferSize=0;
  float frameTime=0.0f; // ms of work, without waiting for the screen
};

class ArcWatch {
  public:
    void start(const String& path, DivSoundTiming* timing);
    void stop();
    void tell(const ArcWatchState& now);
    ~ArcWatch() {
      stop();
    }

  private:
    std::thread thread;
    std::mutex lock;
    std::condition_variable wake;
    bool running=false;
    ArcWatchState state; // since the last line: every button, the slowest frame
    DivSoundTiming* sound=NULL;

    void run(String path);
};

#endif
