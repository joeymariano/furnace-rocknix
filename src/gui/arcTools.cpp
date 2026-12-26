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

// The ARC-D's pages around the song (see arcTracker.cpp):
//
//   GROOVE    patterns of row lengths, for swing and shuffle
//   HELP      every effect, to put in the phrase; and what the buttons do
//   OPTIONS   colors, key repeat... kept between songs
//   SCOPE     what every channel sounds like right now

#include "arcTracker.h"
#include "guiConst.h"

// --- GROOVE -----------------------------------------------------------------------

static const int grooveX=5, grooveWidth=5, groovesShown=5; // in characters
static const int grooveRows=16; // the most a groove can have

// Column 0 is the song's own speed, which is a groove too.
DivGroovePattern* FurnaceGUI::arcGroove(int column) {
  if (column==0) return &e->curSubSong->speeds;
  if (column<0 || column>(int)e->song.grooves.size()) return NULL;
  return &e->song.grooves[column-1];
}

void FurnaceGUI::arcEditGroove(const std::function<void()>& edit) {
  e->lockEngine(edit);
  recalcTimestamps=true;
  MARK_MODIFIED
}

void FurnaceGUI::drawArcGroove(const ArcCanvas& c) {
  const int newColumn=(int)e->song.grooves.size()+1;
  arcGrooveColumn=arcClamp(arcGrooveColumn,newColumn);
  const int firstColumn=MAX(0,arcGrooveColumn-(groovesShown-1));
  const String name=(arcGrooveColumn==0)?"":(arcGrooveColumn==newColumn?"NEW":arcHexOr(arcGrooveColumn-1,""));
  drawArcTitle(c,"GROOVE",name,arcGrooveColumn==0?"THE SONG'S SPEED":"TICKS IN EACH ROW");

  for (int row=0; row<grooveRows; row++) arcDrawRowNumber(c,row,row,4);
  for (int i=0; i<groovesShown && firstColumn+i<=newColumn; i++) {
    const int column=firstColumn+i, x=(grooveX+i*grooveWidth)*cell;
    const DivGroovePattern* groove=arcGroove(column);
    const String label=(column==0)?"SONG":(groove==NULL?"NEW":arcHexOr(column-1,""));
    c.text(x,2*cell,label.c_str(),column==0?arcColors.yellow:arcColors.cyan);
    if (i%2==0) c.box(x-3,listTop*cell-4,grooveWidth*cell-2,grooveRows*cell+4,arcColors.shade);
    for (int row=0; row<grooveRows; row++) {
      const bool filled=(groove!=NULL && row<groove->len);
      c.value(x,(listTop+row)*cell,filled?fmt::sprintf("%d",groove->val[row]).c_str():"--",
        filled?arcColors.text:arcColors.dim,column==arcGrooveColumn && row==arcGrooveRow);
    }
  }

  const DivGroovePattern* groove=arcGroove(arcGrooveColumn);
  c.text(cell,22*cell,"MORE TICKS: A LONGER ROW.",arcColors.dim);
  c.text(cell,23*cell,"8 AND 4 SWING, 6 AND 6 DON'T.",arcColors.dim);
  if (arcGrooveColumn>0 && groove!=NULL) {
    c.text(cell,25*cell,fmt::sprintf("IN A PHRASE: EFFECT 09 %.2X",arcGrooveColumn-1).c_str(),arcColors.text);
  }
  if (groove==NULL) {
    drawArcHint(c,"B: NEW GROOVE");
  } else if (arcGrooveRow>=groove->len) {
    drawArcHint(c,"B: ADD ROWS");
  } else {
    drawArcHint(c,arcGrooveHint());
  }
}

// On a filled row.
String FurnaceGUI::arcGrooveHint() {
  const bool isLast=(arcGrooveColumn>0 && arcGrooveColumn==(int)e->song.grooves.size());
  String hint="HOLD B: CHANGE";
  if (arcGrooveRow>0) {
    hint="HOLD B, TAP C: END HERE";
  } else if (isLast) {
    hint="HOLD B, TAP C: REMOVE";
  }
  return (arcGrooveColumn>0)?(hint+"  B,B: USE IT"):hint;
}

void FurnaceGUI::arcMoveGroove(int x, int y) {
  arcGrooveColumn=arcClamp(arcGrooveColumn+x,(int)e->song.grooves.size()+1);
  arcGrooveRow=arcClamp(arcGrooveRow+y,grooveRows-1);
}

// B: a new groove, more rows, or (twice) the song's speed follows this groove
void FurnaceGUI::arcTapGroove() {
  const Uint32 now=SDL_GetTicks();
  const bool doubleTap=(arcTapAt!=0 && now-arcTapAt<arcDoubleTapTime);
  arcTapAt=doubleTap?0:now;
  DivGroovePattern* groove=arcGroove(arcGrooveColumn);
  const int row=arcGrooveRow;

  if (groove==NULL) {
    if (e->song.grooves.size()>=256) {
      arcSay("NO ROOM FOR MORE GROOVES");
      return;
    }
    // starts as the song's own speed, so it's easy to bend from there
    arcEditGroove([this]() {
      e->song.grooves.push_back(e->curSubSong->speeds);
    });
    arcTapAt=0;
  } else if (row>=groove->len) {
    arcEditGroove([groove,row]() {
      for (int i=groove->len; i<=row; i++) groove->val[i]=groove->val[groove->len-1];
      groove->len=row+1;
    });
    arcTapAt=0;
  } else if (doubleTap && arcGrooveColumn>0) {
    arcEditGroove([this,groove]() {
      e->curSubSong->speeds=*groove;
    });
    arcSay("THE SONG USES THIS GROOVE NOW");
  }
}

void FurnaceGUI::arcChangeGroove(int small, int big) {
  DivGroovePattern* groove=arcGroove(arcGrooveColumn);
  if (groove==NULL || arcGrooveRow>=groove->len) return;
  const int row=arcGrooveRow;
  const int ticks=MAX(1,MIN(groove->val[row]+small+big*4,255));
  arcEditGroove([groove,row,ticks]() {
    groove->val[row]=ticks;
  });
}

// The groove ends before this row. On the first row, the last groove goes away;
// others stay, because effect 09 counts on their numbers.
void FurnaceGUI::arcCutGroove() {
  DivGroovePattern* groove=arcGroove(arcGrooveColumn);
  const int row=arcGrooveRow;
  if (groove==NULL || row>=groove->len) return;
  if (row>0) {
    arcEditGroove([groove,row]() {
      groove->len=row;
    });
  } else if (arcGrooveColumn>0 && arcGrooveColumn==(int)e->song.grooves.size()) {
    arcEditGroove([this]() {
      e->song.grooves.pop_back();
    });
  } else {
    arcSay("ONE ROW HAS TO STAY");
  }
}

// --- HELP -------------------------------------------------------------------------

static const int helpRows=18; // the list; the full text goes below it
static const int helpTextWidth=32;

// What the buttons do, for the other half of the page.
// "HOLD B, C": keep B down, then tap C. A line without a second half is a heading.
static const char* const buttonHelp[][2]={
  {"D-PAD","MOVE"},
  {"B","PUT IN, LISTEN"},
  {"HOLD B + D-PAD","CHANGE IT"},
  {"HOLD C + D-PAD","OTHER PAGES"},
  {"HOLD A + D-PAD","NEXT CHANNEL..."},
  {"START","PLAY, STOP"},
  {"HOLD C, B","PLAY FROM HERE"},
  {"X  Y  Z","MUTE, SOLO, ALL ON"},
  {"L2  R2","UNDO, REDO"},
  {"F, BY THE VOLUME","CLOSE FURNACE"},
  {"SONG AND PHRASE",""},
  {"HOLD B, A","COPY"},
  {"C, C","PASTE"},
  {"HOLD A, B","MARK A BLOCK"},
  {"","THEN B COPIES IT"},
  {"PHRASE",""},
  {"HOLD B, C","CUT"},
  {"HOLD B, C, C","NOTE OFF"},
  {"A IN A BLOCK","CUT THE BLOCK"},
  {"SONG",""},
  {"B, B","CLONE THE PATTERN"},
  {"HOLD B, C","NEW EMPTY PATTERN"},
  {"HOLD A, START","TAKE OUT, CLOSE UP"},
  {"HOLD C, START","INSERT THE COPY"}
};
static const int buttonHelpCount=sizeof(buttonHelp)/sizeof(buttonHelp[0]);

// The same rules as Furnace's effect list: panning effects depend on the chip.
bool FurnaceGUI::arcEffectWorks(int effect) {
  const int chan=cursor.xCoarse;
  if (e->getEffectDesc(effect,chan)==NULL) return false;
  if (fxColors[effect]!=GUI_COLOR_PATTERN_EFFECT_PANNING) return true;

  DivDispatch* chip=e->getDispatch(e->song.dispatchOfChan[chan]);
  if (chip==NULL) return true;
  const bool finePanning=(effect==0x80 || effect==0x83 || effect==0x84);
  const bool surround=(effect>=0x88 && effect<=0x8f);
  if (chip->getOutputCount()<2) return false;
  if (finePanning) return chip->hasSoftPan(e->song.dispatchChanOfChan[chan]);
  return !surround || chip->getOutputCount()>2;
}

// Lists the effects of this channel and goes to the one in the phrase.
void FurnaceGUI::arcFindHelp() {
  const char* previous=NULL;
  arcHelpEffects.clear();
  for (int i=0; i<256; i++) {
    // some effects span a range of numbers with one description
    const char* description=e->getEffectDesc(i,cursor.xCoarse);
    if (description!=previous && arcEffectWorks(i)) arcHelpEffects.push_back(i);
    previous=description;
  }

  const int column=cursor.xFine;
  arcHelpRow=arcClamp(arcHelpRow,(int)arcHelpEffects.size()-1);
  if (column<=DIV_PAT_VOL) return;
  const int effect=arcRow()[DIV_PAT_IS_EFFECT(column)?column:(column-1)];
  for (size_t i=0; i<arcHelpEffects.size(); i++) {
    if (effect>=0 && arcHelpEffects[i]<=effect) arcHelpRow=i;
  }
}

// Long text over several lines, broken at spaces.
static void drawWrapped(const ArcCanvas& c, int x, int y, String text, int width, ImU32 color) {
  while (!text.empty()) {
    size_t end=text.size();
    if ((int)end>width) {
      end=text.rfind(' ',width);
      if (end==String::npos || end==0) end=width;
    }
    c.text(x*cell,y*cell,text.substr(0,end).c_str(),color);
    y++;
    text=text.substr(MIN(text.size(),end+(end<text.size() && text[end]==' '?1:0)));
  }
}

void FurnaceGUI::drawArcHelp(const ArcCanvas& c) {
  if (arcHelpButtons) {
    drawArcTitle(c,"HELP","","BUTTONS");
    for (int i=0; i<buttonHelpCount; i++) {
      const bool isHeading=(buttonHelp[i][1][0]==0);
      c.text(cell,(3+i)*cell,buttonHelp[i][0],isHeading?arcColors.yellow:arcColors.cyan);
      c.text(16*cell,(3+i)*cell,buttonHelp[i][1],arcColors.text);
    }
    drawArcHint(c,"HOLD A + LEFT/RIGHT: EFFECTS");
    return;
  }

  drawArcTitle(c,"HELP","",String("EFFECTS ON ")+e->getChannelShortName(cursor.xCoarse));
  const int count=(int)arcHelpEffects.size();
  const int firstRow=arcFirstRowShown(arcHelpRow,count,helpRows);
  for (int line=0; line<helpRows && firstRow+line<count; line++) {
    const int effect=arcHelpEffects[firstRow+line];
    const String text=arcUpperCase(e->getEffectDesc(effect,cursor.xCoarse)); // "04xy: Vibrato (...)"
    const size_t colon=text.find(':');
    const int y=(3+line)*cell;
    c.value(cell,y,text.substr(0,colon).c_str(),arcColors.pink,firstRow+line==arcHelpRow);
    if (colon!=String::npos) c.text(6*cell,y,text.substr(MIN(text.size(),colon+2),sideStripX-7).c_str(),arcColors.text);
  }

  if (arcHelpRow<count) {
    c.box(0,(4+helpRows)*cell-4,sideStripX*cell,(hintY-4-helpRows)*cell+8,arcColors.panel);
    drawWrapped(c,1,4+helpRows,arcUpperCase(e->getEffectDesc(arcHelpEffects[arcHelpRow],cursor.xCoarse)),helpTextWidth,arcColors.yellow);
  }
  drawArcHint(c,"B: USE IT  HOLD A + RIGHT: BUTTONS");
}

void FurnaceGUI::arcMoveHelp(int y) {
  arcHelpRow=arcClamp(arcHelpRow+y,(int)arcHelpEffects.size()-1);
}

// The effect goes where the cursor is in the phrase, and we go there to set
// its value.
void FurnaceGUI::arcTapHelp() {
  if (arcHelpButtons || arcHelpRow>=(int)arcHelpEffects.size()) return;
  if (cursor.xFine<=DIV_PAT_VOL) cursor.xFine=DIV_PAT_FX(0);
  if (DIV_PAT_IS_EFFECT_VAL(cursor.xFine)) cursor.xFine--;
  arcPage=ARC_PAGE_PHRASE;
  arcSelectCursor();
  arcWriteCell(arcHelpEffects[arcHelpRow]);
  arcRemember();
  cursor.xFine++;
  if (arcRow()[cursor.xFine]<0) arcWriteCell(0);
  arcSelectCursor();
}

// --- OPTIONS ----------------------------------------------------------------------

std::vector<ArcField> FurnaceGUI::arcOptionFields() {
  std::vector<ArcField> fields;
  int y=4;
  const auto addOption=[&](const char* label, const String& shown, int value, int min, int max, const char* hint, const std::function<void(int)>& set) {
    fields.push_back(arcNumberField(label,1,13,y,shown,value,min,max,1,hint,set));
    fields.back().inSong=false;
    y+=2;
  };
  addOption("COLORS",arcColors.name,arcPalette,0,arcPaletteCount()-1,"HOLD B: CHOOSE",[this](int value) {
    arcPalette=value;
  });
  addOption("KEY DELAY",fmt::sprintf("%d",arcKeyDelay),arcKeyDelay,4,60,"WAIT BEFORE THE D-PAD REPEATS",[this](int value) {
    arcKeyDelay=value;
  });
  addOption("KEY REPEAT",fmt::sprintf("%d",arcKeyRepeat),arcKeyRepeat,1,30,"TIME BETWEEN REPEATS: 1 IS FASTEST",[this](int value) {
    arcKeyRepeat=value;
  });
  addOption("LISTEN",arcListen?"ON":"OFF",arcListen,0,1,"HEAR NOTES WHILE PUTTING THEM IN",[this](int value) {
    arcListen=value;
  });
  y+=2;
  fields.push_back(arcButtonField("PANIC",1,y,"B: SILENCE A STUCK NOTE",[this]() {
    doAction(GUI_ACTION_PANIC);
    arcSay("ALL QUIET");
  }));
  fields.push_back(arcButtonField("FURNACE MENUS",1,y+2,"B: ALL OF FURNACE.  L2+R2: BACK HERE",[this]() {
    releaseGamepad();
    arcOpenFurnaceMenu();
  }));
  return fields;
}

void FurnaceGUI::drawArcOptions(const ArcCanvas& c) {
  std::vector<ArcField> fields=arcOptionFields();
  drawArcTitle(c,"OPTIONS","","");
  c.text(cell,24*cell,"FURNACE " DIV_VERSION,arcColors.dim);
  c.text(cell,25*cell,"TILDEARROW AND CONTRIBUTORS",arcColors.dim);
  c.text(cell,26*cell,"LOOK AND FONT FROM GENMDDJ",arcColors.dim);
  drawArcFields(c,fields);
}

// Right away: the quit shortcut may not leave Furnace the time to do it.
void FurnaceGUI::arcSaveOptions() {
  commitState(e->getConfObject());
  e->saveConf();
}

// --- SCOPE ------------------------------------------------------------------------

static const int scopeTop=2*cell, scopeHeight=(hintY-2)*cell; // in dots
static const int scopeColumns=2;
static const int scopePoints=112; // one per dot
static const int scopeSamples=1400; // about 20 ms: one wave of a low bass note

// The latest sound of a channel, starting where the wave crosses its middle so
// it stands still on screen.
static std::vector<float> latestWave(const DivDispatchOscBuffer* sound) {
  std::vector<float> recent(scopeSamples*2);
  const unsigned short end=sound->needle>>16;
  float held=0.0f, low=1.0f, high=-1.0f;
  for (size_t i=0; i<recent.size(); i++) {
    const short now=sound->data[(unsigned short)(end-recent.size()+i)];
    if (now!=-1) held=now/32768.0f; // -1 means the same as the one before
    recent[i]=held;
    low=MIN(low,held);
    high=MAX(high,held);
  }

  const float middle=(low+high)*0.5f;
  int start=scopeSamples;
  for (int i=scopeSamples; i>0; i--) {
    if (recent[i-1]<middle && recent[i]>=middle) {
      start=i;
      break;
    }
  }
  std::vector<float> wave(scopePoints);
  for (int i=0; i<scopePoints; i++) {
    wave[i]=recent[MIN((int)recent.size()-1,start+i*scopeSamples/scopePoints)]-middle;
  }
  return wave;
}

void FurnaceGUI::drawArcScope(const ArcCanvas& c) {
  const int channels=e->getTotalChannelCount();
  const int rows=(channels+scopeColumns-1)/scopeColumns;
  const int width=sideStripX*cell/scopeColumns, height=scopeHeight/MAX(1,rows);
  drawArcTitle(c,"SCOPE","",e->getChannelName(cursor.xCoarse));

  std::vector<ImVec2> line(scopePoints);
  for (int i=0; i<channels; i++) {
    const int x=(i%scopeColumns)*width+2, y=scopeTop+(i/scopeColumns)*height;
    const bool muted=e->isChannelMuted(i);
    if (i==cursor.xCoarse) c.box(x-1,y-1,width-2,height-1,arcColors.pink);
    c.box(x,y,width-4,height-3,arcColors.panel);

    const DivDispatchOscBuffer* sound=e->getOscBuffer(i);
    if (sound!=NULL && !muted) {
      const std::vector<float> wave=latestWave(sound);
      const float middle=y+(height-3)*0.5f, tallest=(height-7)*0.5f;
      for (int j=0; j<scopePoints; j++) {
        const float level=MAX(-1.0f,MIN(wave[j]*2.0f,1.0f)); // most channels stay under half
        line[j]=c.at(x+4+j,0);
        line[j].y=c.origin.y+(middle-level*tallest)*c.scale;
      }
      c.dl->AddPolyline(line.data(),scopePoints,arcColors.green,0,c.scale);
      // the volume, as a bar on the right
      const int level=(int)(chanOscVol[i]*(height-7));
      c.box(x+width-10,y+height-5-level,4,level,arcColors.yellow);
    }
    c.text(x+2,y+2,e->getChannelShortName(i),muted?arcColors.red:arcColors.cyan);
  }
  drawArcHint(c,"X: MUTE   Y: SOLO   Z: ALL ON");
}

void FurnaceGUI::arcMoveScope(int x, int y) {
  const int target=cursor.xCoarse+x+y*scopeColumns;
  if (target>=0 && target<e->getTotalChannelCount()) cursor.xCoarse=target;
}
