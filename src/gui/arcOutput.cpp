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

// OUTPUT and BT QUALITY on the ARC-D's OPTIONS page: the speaker or Bluetooth
// earbuds, and how those get the sound. ROCKNIX does the switching: its commands are
// in tools/rocknix/sound-output.sh, which Furnace.sh names in FURNACE_SOUND_OUTPUT.
//
// Connecting earbuds takes seconds, so all of it runs in the background.

#include "arcTracker.h"

// What to run, or nothing if there's no script (not on ROCKNIX).
static String soundCommand(const String& what) {
  const char* script=getenv("FURNACE_SOUND_OUTPUT");
  return (script==NULL)?"":("\""+String(script)+"\" "+what+" 2>/dev/null");
}

// The lines of a list: id, name, and 1 if it's the one in use, with tabs between.
static std::vector<ArcSoundChoice> soundChoices(const String& what) {
  std::vector<ArcSoundChoice> ret;
  FILE* list=popen(soundCommand(what).c_str(),"r");
  if (list==NULL) return ret;
  char line[256];
  while (fgets(line,sizeof(line),list)!=NULL) {
    const String text=line;
    const size_t first=text.find('\t'), second=text.rfind('\t');
    if (first==String::npos || first==second) continue;
    ret.push_back({text.substr(0,first),arcUpperCase(text.substr(first+1,second-first-1)),text[second+1]=='1'});
  }
  pclose(list);
  return ret;
}

// Runs a command (none: only look), then finds out how things are now.
void FurnaceGUI::arcAskSoundOutput(const String& command) {
  if (soundCommand("").empty() || arcSoundTask.valid()) return;
  arcSoundTask=std::async(std::launch::async,[command]() {
    ArcSoundOutput ret;
    if (!command.empty()) ret.worked=(system(soundCommand(command).c_str())==0);
    ret.outputs=soundChoices("outputs");
    ret.qualities=soundChoices("qualities");
    return ret;
  });
}

// Once per frame while OPTIONS is open.
void FurnaceGUI::arcUpdateSoundOutput() {
  if (!arcSoundTask.valid()) return;
  WAKE_UP; // no power-saving sleep: the answer has to show up
  if (arcSoundTask.wait_for(std::chrono::seconds(0))!=std::future_status::ready) return;
  arcSoundOutput=arcSoundTask.get();
  if (!arcSoundOutput.worked) arcSay("COULD NOT CONNECT: ARE THEY ON?");
}

// A field that steps through a list; the script does the switching.
ArcField FurnaceGUI::arcSoundField(const char* label, int y, const std::vector<ArcSoundChoice>& choices,
  const char* command, const char* hint) {
  int current=-1;
  for (size_t i=0; i<choices.size(); i++) {
    if (choices[i].inUse) current=i;
  }
  const bool isBusy=arcSoundTask.valid();
  const String shown=isBusy?"...":(current<0?"--":choices[current].name.substr(0,20));
  const int last=(int)choices.size()-1;
  ArcField field=arcNumberField(label,{1,13,y},shown,{current,0,last,1},hint,[this,choices,current,isBusy,command](int value) {
    // it's still switching, or there's nothing to switch to
    if (isBusy || value==current || value<0 || value>=(int)choices.size()) return;
    arcAskSoundOutput(String(command)+" "+choices[value].id);
  });
  field.inSong=false; // about the ARC-D, not the song
  return field;
}
