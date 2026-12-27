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

#include "arcWatch.h"
#include "../fileutils.h"
#include "../ta-log.h"
#include <SDL.h>
#include <dirent.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static const long biggestFile=4*1024*1024; // about ten hours of playing
static const int quietAfter=5; // seconds without music or buttons, then it stops writing

// --- reading Linux's own numbers (0 on other systems) ------------------------------

// The number at the start of a file, which is how Linux tells most things.
static long numberFrom(const char* path) {
  long number=0;
  FILE* f=fopen(path,"r");
  if (f==NULL) return 0;
  if (fscanf(f,"%ld",&number)!=1) number=0;
  fclose(f);
  return number;
}

// Time the processor spent since it started: working, and in all.
struct CpuTime {
  long long busy=0, all=0, furnace=0;
};

// Counts up from when the ARC-D started: the difference of two is what one second took.
static CpuTime cpuTime() {
  CpuTime ret;
  // all four cores together: the first line of /proc/stat
  FILE* f=fopen("/proc/stat","r");
  if (f!=NULL) {
    long long user=0, niced=0, system=0, idle=0, disk=0, irq=0, softIrq=0;
    if (fscanf(f,"cpu %lld %lld %lld %lld %lld %lld %lld",&user,&niced,&system,&idle,&disk,&irq,&softIrq)==7) {
      ret.busy=user+niced+system+irq+softIrq;
      ret.all=ret.busy+idle+disk;
    }
    fclose(f);
  }
  // only Furnace
  f=fopen("/proc/self/stat","r");
  if (f!=NULL) {
    long long user=0, system=0;
    // fields 14 and 15; the name before them has no spaces
    if (fscanf(f,"%*s %*s %*s %*s %*s %*s %*s %*s %*s %*s %*s %*s %*s %lld %lld",&user,&system)==2) ret.furnace=user+system;
    fclose(f);
  }
  return ret;
}

// Linux lists every connection as hci0:something
static bool bluetoothConnected() {
  DIR* folder=opendir("/sys/class/bluetooth");
  if (folder==NULL) return false;
  bool found=false;
  while (const dirent* i=readdir(folder)) {
    if (strchr(i->d_name,':')!=NULL) found=true;
  }
  closedir(folder);
  return found;
}

// Such as "1+RIGHT"; the numbers are SDL's (see ArcButtons in arcTracker.h).
static String buttonNames(unsigned int buttons) {
  static const struct {
    int button;
    const char* name;
  } names[]={
    {SDL_CONTROLLER_BUTTON_DPAD_UP,"UP"}, {SDL_CONTROLLER_BUTTON_DPAD_DOWN,"DOWN"},
    {SDL_CONTROLLER_BUTTON_DPAD_LEFT,"LEFT"}, {SDL_CONTROLLER_BUTTON_DPAD_RIGHT,"RIGHT"},
    {SDL_CONTROLLER_BUTTON_START,"START"}
  };
  String ret;
  for (int i=0; i<SDL_CONTROLLER_BUTTON_MAX; i++) {
    // one bit per button
    if (!(buttons&(1u<<i))) continue;
    String name=fmt::sprintf("%d",i);
    for (const auto& j: names) {
      if (j.button==i) name=j.name;
    }
    if (!ret.empty()) ret+="+";
    ret+=name;
  }
  return ret;
}

// --- the watcher ---------------------------------------------------------------------

// Does nothing if it's already running.
void ArcWatch::start(const String& path, DivSoundTiming* timing) {
  if (thread.joinable()) return;
  sound=timing;
  running=true;
  thread=std::thread([this,path]() {
    run(path);
  });
}

// Wakes it up and waits until it has closed its file.
void ArcWatch::stop() {
  if (!thread.joinable()) return;
  {
    std::lock_guard<std::mutex> guard(lock);
    running=false;
  }
  wake.notify_all();
  thread.join();
}

// Between two lines there are many frames: keeps what stands out in any of them.
void ArcWatch::tell(const ArcWatchState& now) {
  std::lock_guard<std::mutex> guard(lock);
  const unsigned int buttons=state.buttons|now.buttons;
  const float slowest=MAX(state.frameTime,now.frameTime);
  const bool backup=state.backup || now.backup;
  state=now;
  state.buttons=buttons;
  state.frameTime=slowest;
  state.backup=backup;
}

// The thread itself: a line a second until stop().
void ArcWatch::run(String path) {
  if (numberFrom("/proc/self/stat")==0) return; // not Linux: nothing to read
  // a file that got too big moves aside, and a new one starts
  struct stat info;
  if (stat(path.c_str(),&info)==0 && info.st_size>biggestFile) {
    rename(path.c_str(),(path+".old").c_str());
  }
  FILE* f=ps_fopen(path.c_str(),"a");
  if (f==NULL) {
    logW("could not write the watcher's file: %s",strerror(errno));
    return;
  }
  fprintf(f,"time,page,buttons,playing,load,worst,wait,late,gap,frame,cpu,furnace,mhz,temp,bluetooth,backup,chip,buffer,song\n");

  CpuTime before=cpuTime();
  int quiet=0;
  std::unique_lock<std::mutex> guard(lock);
  while (running) {
    // one second, or until stop() wakes it up
    wake.wait_for(guard,std::chrono::seconds(1),[this]() {
      return !running;
    });
    // take what the screen told it, and start counting anew
    const ArcWatchState now=state;
    state.buttons=0;
    state.frameTime=0.0f;
    state.backup=false;
    guard.unlock(); // so that the screen never waits for the file

    // how busy the processor was, in percent
    const CpuTime after=cpuTime();
    const long long passed=MAX(1LL,after.all-before.all);
    const int cpu=(int)(100*(after.busy-before.busy)/passed);
    const int furnace=(int)(100*(after.furnace-before.furnace)/passed);
    before=after;

    // what the sound thread counted, also anew from here
    const unsigned int buffers=sound->buffers.exchange(0), late=sound->late.exchange(0);
    const unsigned int load=sound->totalLoad.exchange(0), worst=sound->worstLoad.exchange(0);
    const unsigned int wait=sound->worstWait.exchange(0), gap=sound->worstGap.exchange(0);

    // nothing going on for a while: no lines, unless the sound was late
    quiet=(now.playing || now.buttons!=0)?0:(quiet+1);
    if (quiet<=quietAfter || late>0) {
      char when[32]="";
      const time_t seconds=time(NULL);
      struct tm local;
      if (localtime_r(&seconds,&local)!=NULL) strftime(when,sizeof(when),"%m-%d %H:%M:%S",&local);
      fprintf(f,"%s,%s,%s,%d,%u,%u,%.1f,%u,%.1f,%.1f,%d,%d,%ld,%ld,%d,%d,%s,%d,%s\n",
        when,now.page.c_str(),buttonNames(now.buttons).c_str(),now.playing,
        buffers>0?load/buffers/10:0,worst/10,wait/1000.0f,late,gap/1000.0f,now.frameTime,cpu,furnace,
        numberFrom("/sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq")/1000,
        numberFrom("/sys/class/thermal/thermal_zone0/temp")/1000,
        bluetoothConnected(),now.backup,now.fmChip.c_str(),now.bufferSize,now.song.c_str());
      fflush(f);
    }
    guard.lock();
  }
  fclose(f);
}
