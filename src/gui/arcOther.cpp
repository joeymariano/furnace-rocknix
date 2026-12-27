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

// OTHER on the ARC-D's OPTIONS page: a list of things to look at while a song plays.
// Each takes OPTIONS' place until A goes back to the list. In the list and here, the
// buttons work as in a menu (arcMenus.cpp).

#include "arcTracker.h"
#include "../ta-log.h"
#include "../fileutils.h"

static const int otherTop=2, otherRows=26; // in characters
static const int barX=5, barWidth=28;

// One of the views, or NULL if there's none by that number. A new one only needs a line
// here and its draw function.
const OtherView* FurnaceGUI::arcOtherView(int which) {
  static const OtherView views[]={
    {"LEVELS", "B: HOW LOUD EVERY CHANNEL IS", &FurnaceGUI::drawArcLevels},
    {"REGISTERS", "B: WHAT THE CHIPS ARE TOLD", &FurnaceGUI::drawArcRegisters},
    {"MEMORY", "B: ROOM FOR SAMPLES", &FurnaceGUI::drawArcMemory},
    {"STATS", "B: HOW WELL THE ARC-D KEEPS UP", &FurnaceGUI::drawArcStats},
    {"MESSAGES", "B: WHAT FURNACE HAS TO SAY", &FurnaceGUI::drawArcMessages}
  };
  static const int count=sizeof(views)/sizeof(views[0]);
  return (which>=0 && which<count)?&views[which]:NULL;
}

// Shows one of them, from the top.
void FurnaceGUI::arcOpenOther(int which) {
  arcOther=which;
  arcOtherRow=0;
  arcWorstLoad=0.0f;
}

// Closing Furnace and its warnings come first.
bool FurnaceGUI::arcShowsOther() {
  return arcOtherView(arcOther)!=NULL && arcDialogText.empty() && !arcCloseMenu && arcExported=="";
}

// Back to OPTIONS, out of the list too.
void FurnaceGUI::arcCloseOther() {
  arcOther=-1;
  arcOtherList=false;
}

// The buttons in a view: move through it, play, or back to the list.
void FurnaceGUI::arcPressInOther(int button) {
  switch (button) {
    case SDL_CONTROLLER_BUTTON_DPAD_UP: arcOtherRow--; break;
    case SDL_CONTROLLER_BUTTON_DPAD_DOWN: arcOtherRow++; break;
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT: arcOtherRow-=otherRows/2; break;
    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: arcOtherRow+=otherRows/2; break;
    case ARC_START: arcPlayOrStop(); break;
    case ARC_A: arcOther=-1; break;
  }
}

// What every view has around it.
void FurnaceGUI::drawArcOther(const ArcCanvas& c) {
  WAKE_UP; // no power-saving sleep: everything here moves
  drawArcTitle(c,arcOtherView(arcOther)->title,"","");
  (this->*arcOtherView(arcOther)->draw)(c);
  drawArcHint(c,"A: BACK   START: PLAY");
}

// More lines than fit: up and down move through them.
void FurnaceGUI::drawArcLines(const ArcCanvas& c, const std::vector<String>& lines) {
  arcOtherRow=MAX(0,MIN(arcOtherRow,(int)lines.size()-otherRows));
  for (int i=0; i<otherRows && arcOtherRow+i<(int)lines.size(); i++) {
    const String& line=lines[arcOtherRow+i];
    const bool isHeading=(!line.empty() && line[0]=='#');
    // its # only marks it as a heading, and isn't shown
    const char* shown=line.c_str()+(isHeading?1:0);
    c.text(pageX*cell,(otherTop+i)*cell,shown,isHeading?arcColors.cyan:arcColors.text);
  }
}

// A short label with a bar behind it. Level: 0 to 1.
static void drawBar(const ArcCanvas& c, int row, const String& label, float level, ImU32 color) {
  const int y=row*cell, width=barWidth*cell;
  c.text(pageX*cell,y,label.c_str(),arcColors.dim);
  c.box(barX*cell,y,width,cell-1,arcColors.panel);
  c.box(barX*cell,y,(int)(width*MAX(0.0f,MIN(level,1.0f))),cell-1,color);
}

// Every channel's volume, red if it's muted, and the mix of all of them.
void FurnaceGUI::drawArcLevels(const ArcCanvas& c) {
  const int channels=MIN(e->getTotalChannelCount(),otherRows-3);
  for (int i=0; i<channels; i++) {
    const bool muted=e->isChannelMuted(i);
    const String name=String(e->getChannelShortName(i)).substr(0,3);
    drawBar(c,otherTop+i,name,chanOscVol[i],muted?arcColors.red:arcColors.green);
  }

  // what comes out, from the last moments of sound; red: too loud, it's cut off
  static const int samples=2048;
  static const char* const sides[]={"L","R"};
  for (int i=0; i<2; i++) {
    float loudest=0.0f;
    if (e->oscBuf[i]!=NULL) {
      for (int j=1; j<=samples; j++) loudest=MAX(loudest,fabsf(e->oscBuf[i][(e->oscWritePos-j)&0x7fff]));
    }
    drawBar(c,otherTop+channels+1+i,sides[i],loudest,loudest>=0.99f?arcColors.red:arcColors.yellow);
  }
}

// The numbers in the chips, 8 or 16 bits each, with the address of the first on every
// line.
void FurnaceGUI::drawArcRegisters(const ArcCanvas& c) {
  std::vector<String> lines;
  // one chip after the other
  for (int i=0; i<e->song.systemLen; i++) {
    if (i>0) lines.push_back("");
    lines.push_back("#"+arcUpperCase(e->getSystemName(e->song.system[i])).substr(0,pageWidth));
    int size=0, depth=8;
    const unsigned char* bytes=e->getRegisterPool(i,size,depth);
    // not every chip lets Furnace see them
    if (bytes==NULL || depth>16) {
      lines.push_back("NOTHING TO SEE");
      continue;
    }
    const unsigned short* words=(const unsigned short*)bytes;
    const int perLine=(depth==16)?5:8; // as many as fit
    for (int from=0; from<size; from+=perLine) {
      String line=fmt::sprintf("%.3X",from);
      for (int j=from; j<MIN(size,from+perLine); j++) {
        line+=(depth==16)?fmt::sprintf(" %.4X",words[j]):fmt::sprintf(" %.2X",bytes[j]);
      }
      lines.push_back(line);
    }
  }
  drawArcLines(c,lines);
}

// How much room the samples take, for chips that have their own memory.
void FurnaceGUI::drawArcMemory(const ArcCanvas& c) {
  int row=otherTop;

  // all samples together
  size_t total=0;
  for (DivSample* i: e->song.sample) total+=i->getCurBufLen();
  const int samples=(int)e->song.sample.size(), totalSize=(int)((total+1023)/1024); // in K, rounded up
  c.text(pageX*cell,row*cell,fmt::sprintf("%d SAMPLES, %dK",samples,totalSize).c_str(),arcColors.text);
  row+=2;

  // each chip can have several memories, or none: its name, how full it is, and a bar
  bool hasMemory=false;
  for (int i=0; i<e->song.systemLen; i++) {
    DivDispatch* chip=e->getDispatch(i);
    for (int j=0; chip!=NULL && row+3<otherTop+otherRows; j++) {
      const DivMemoryComposition* memory=chip->getMemCompo(j);
      if (memory==NULL) break;
      if (memory->capacity==0) continue;
      hasMemory=true;
      const float used=(float)memory->used/memory->capacity;
      const String chipName=arcUpperCase(e->getSystemName(e->song.system[i])).substr(0,pageWidth);
      const String room=fmt::sprintf(": %dK OF %dK",(int)(memory->used/1024),(int)(memory->capacity/1024));
      c.text(pageX*cell,row*cell,chipName.c_str(),arcColors.cyan);
      c.text(pageX*cell,(row+1)*cell,(arcUpperCase(memory->name)+room).c_str(),arcColors.text);
      drawBar(c,row+2,fmt::sprintf("%d%%",(int)(100.0f*used)),used,used>=1.0f?arcColors.red:arcColors.green);
      row+=4;
    }
  }
  if (!hasMemory) {
    c.text(pageX*cell,row*cell,"NO MEMORY FOR SAMPLES IN THESE",arcColors.dim);
    c.text(pageX*cell,(row+1)*cell,"CHIPS: THE GAME'S CARTRIDGE",arcColors.dim);
    c.text(pageX*cell,(row+2)*cell,"HOLDS THEM.",arcColors.dim);
  }
}

// How hard the ARC-D has to work, and what's in the song.
void FurnaceGUI::drawArcStats(const ArcCanvas& c) {
  // the sound is made in pieces: each has to be done before the last one has played
  const TAAudioDesc& audio=e->getAudioDescGot();
  const float bufferTime=1000.0f*audio.bufsize/MAX(1.0,audio.rate); // ms
  const float load=e->processTime/1000000.0f/MAX(0.001f,bufferTime);
  arcWorstLoad=MAX(arcWorstLoad,load);
  drawBar(c,otherTop,"NOW",load,arcColors.green);
  drawBar(c,otherTop+1,"TOP",arcWorstLoad,arcWorstLoad>=1.0f?arcColors.red:arcColors.yellow);
  c.text(pageX*cell,(otherTop+2)*cell,"OF THE TIME THE SOUND MAY TAKE",arcColors.dim);

  // a label and a number each; the empty one is a gap
  const std::vector<std::pair<const char*,String>> lines={
    {"FM CHIP",settings.ym2612Core==1?"YMFM":"NUKED"},
    {"BUFFER",fmt::sprintf("%d, %d MS",(int)audio.bufsize,(int)bufferTime)},
    {"SOUND TOO LATE",fmt::sprintf("%d TIMES",(int)e->soundTiming.lateEver)},
    {"SCREEN",fmt::sprintf("%d A SECOND",(int)(ImGui::GetIO().Framerate+0.5f))},
    {"",""},
    {"INSTRUMENTS",fmt::sprintf("%d",(int)e->song.ins.size())},
    {"SAMPLES",fmt::sprintf("%d",(int)e->song.sample.size())},
    {"WAVES",fmt::sprintf("%d",(int)e->song.wave.size())},
    {"SONG ROWS",fmt::sprintf("%d",(int)e->curSubSong->ordersLen)}
  };
  int row=otherTop+4;
  for (const auto& i: lines) {
    c.text(pageX*cell,row*cell,i.first,arcColors.dim);
    c.text(17*cell,row*cell,i.second.c_str(),arcColors.text);
    row+=2;
  }
}

// The newest at the bottom. Only the ones that matter: Furnace writes far more.
void FurnaceGUI::drawArcMessages(const ArcCanvas& c) {
  std::vector<String> lines;
  const int newest=logPosition;
  for (int i=0; i<TA_LOG_SIZE && (int)lines.size()<otherRows; i++) {
    const LogEntry& entry=logEntries[(newest-i)&(TA_LOG_SIZE-1)];
    if (!entry.ready || entry.loglevel>LOGLEVEL_INFO) continue;
    const std::vector<String> wrapped=arcWrapText(arcUpperCase(entry.text),pageWidth);
    lines.insert(lines.begin(),wrapped.begin(),wrapped.end());
  }
  if ((int)lines.size()>otherRows) lines.erase(lines.begin(),lines.end()-otherRows);
  drawArcLines(c,lines);
}
