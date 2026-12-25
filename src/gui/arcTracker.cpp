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

// The ARC-D pages: Furnace as a button-driven tracker in the style of
// GENMDDJ and LSDJ, made for the Anbernic RG ARC-D (640x480, Sega pad).
// Design: tools/rocknix/tracker-interface.md. Buttons: gamepad.cpp.
//
//   SONG    the orders: a pattern number per channel
//   PHRASE  one channel's pattern

#include "gui.h"
#include "arcFont.h"
#include <cctype>

// --- drawing ------------------------------------------------------------------
//
// Everything is drawn on a grid of 40x30 characters of 8x8 dots (GENMDDJ's
// screen), scaled up by a whole number so the pixels stay sharp.

static const int gridCols=40, gridRows=30;
static const int cell=8; // dots per character
static const int fontTexCols=16, fontTexRows=6;

// Dracula colors
static const ImU32 colorBack=IM_COL32(0x28,0x2a,0x36,255);
static const ImU32 colorPanel=IM_COL32(0x21,0x22,0x2c,255);
static const ImU32 colorShade=IM_COL32(0x34,0x37,0x46,255);
static const ImU32 colorText=IM_COL32(0xf8,0xf8,0xf2,255);
static const ImU32 colorDim=IM_COL32(0x62,0x72,0xa4,255);
static const ImU32 colorCyan=IM_COL32(0x8b,0xe9,0xfd,255);
static const ImU32 colorGreen=IM_COL32(0x50,0xfa,0x7b,255);
static const ImU32 colorOrange=IM_COL32(0xff,0xb8,0x6c,255);
static const ImU32 colorPink=IM_COL32(0xff,0x79,0xc6,255);
static const ImU32 colorPurple=IM_COL32(0xbd,0x93,0xf9,255);
static const ImU32 colorRed=IM_COL32(0xff,0x55,0x55,255);
static const ImU32 colorYellow=IM_COL32(0xf1,0xfa,0x8c,255);

// Page layout, in characters
static const int listTop=4, listRows=24; // the numbered rows
static const int sideStripX=34;
static const int hintY=28;
static const int songChannelsX=3, songChannelWidth=3, songChannelsShown=10;
static const int phraseNoteX=4, phraseInsX=9, phraseVolX=12;
static const int phraseEffectX=15, phraseEffectWidth=5, phraseEffectsShown=4;

static const Uint32 doubleTapTime=350; // ms

// Draws text and boxes on the grid. Positions are in dots (8 per character).
struct ArcCanvas {
  ImDrawList* dl;
  ImTextureID font;
  ImVec2 origin, uvScale;
  float scale;

  ImVec2 at(int x, int y) const {
    return ImVec2(origin.x+x*scale,origin.y+y*scale);
  }
  void box(int x, int y, int w, int h, ImU32 color) const {
    dl->AddRectFilled(at(x,y),at(x+w,y+h),color);
  }
  void text(int x, int y, const char* str, ImU32 color) const {
    for (; *str; str++, x+=cell) {
      const int glyph=(unsigned char)*str-ARC_FONT_FIRST;
      if (glyph<=0 || glyph>=ARC_FONT_COUNT) continue; // 0 is a space
      const float u=(float)(glyph%fontTexCols)/fontTexCols;
      const float v=(float)(glyph/fontTexCols)/fontTexRows;
      dl->AddImage(font,at(x,y),at(x+cell,y+cell),
        ImVec2(u*uvScale.x,v*uvScale.y),
        ImVec2((u+1.0f/fontTexCols)*uvScale.x,(v+1.0f/fontTexRows)*uvScale.y),color);
    }
  }
  // a value; under the cursor it's dark on a pink block
  void value(int x, int y, const char* str, ImU32 color, bool selected) const {
    if (selected) box(x-1,y-1,(int)strlen(str)*cell+1,cell+1,colorPink);
    text(x,y,str,selected?colorBack:color);
  }
  // the row that's playing
  void playhead(int x, int y) const {
    for (int i=0; i<4; i++) box(x+i,y+i,1,7-2*i,colorGreen);
  }
};

static String hexOr(int value, const char* empty) {
  return value<0?String(empty):fmt::sprintf("%.2X",value);
}

FurnaceGUITexture* FurnaceGUI::arcFontTexture() {
  if (arcFontTex!=NULL && rend->isTextureValid(arcFontTex)) return arcFontTex;

  const int width=fontTexCols*cell, height=fontTexRows*cell;
  arcFontTex=rend->createTexture(false,width,height,false,GUI_TEXFORMAT_ABGR32);
  if (arcFontTex==NULL) return NULL;
  std::vector<unsigned int> pixels(width*height,0x00ffffff);
  for (int glyph=0; glyph<ARC_FONT_COUNT; glyph++) {
    const int left=(glyph%fontTexCols)*cell, top=(glyph/fontTexCols)*cell;
    for (int y=0; y<cell; y++) {
      for (int x=0; x<cell; x++) {
        if (arcFont[glyph][y]&(0x80>>x)) pixels[(top+y)*width+left+x]=0xffffffff;
      }
    }
  }
  rend->updateTexture(arcFontTex,pixels.data(),width*4);
  return arcFontTex;
}

// The first row to show so the cursor stays in the middle of a long list.
static int firstRowShown(int cursorRow, int rowCount) {
  return MAX(0,MIN(cursorRow-listRows/2,rowCount-listRows));
}

// Row numbers, shaded every other beat as in LSDJ.
static void drawRowNumber(const ArcCanvas& c, int line, int row, int rowsPerBeat) {
  const int y=(listTop+line)*cell;
  const bool shaded=((row/MAX(1,rowsPerBeat))%2)==0;
  if (shaded) c.box(3,y-1,18,cell+1,colorOrange);
  c.text(4,y,fmt::sprintf("%.2X",row).c_str(),shaded?colorBack:colorText);
}

void FurnaceGUI::drawArcTracker() {
  FurnaceGUITexture* fontTex=arcFontTexture();
  if (fontTex==NULL) return;
  arcKeepCursorInSong();

  ImGui::SetNextWindowPos(ImVec2(0.0f,0.0f));
  ImGui::SetNextWindowSize(ImVec2(canvasW,canvasH));
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,ImVec2(0.0f,0.0f));
  ImGui::PushStyleColor(ImGuiCol_WindowBg,colorBack);
  if (ImGui::Begin("ArcTracker",NULL,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoNav|ImGuiWindowFlags_NoDocking|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoBringToFrontOnFocus)) {
    ArcCanvas c;
    c.dl=ImGui::GetWindowDrawList();
    c.font=rend->getTextureID(fontTex);
    c.uvScale=ImVec2(rend->getTextureU(fontTex),rend->getTextureV(fontTex));
    c.scale=MAX(1.0f,floorf(MIN((float)canvasW/(gridCols*cell),(float)canvasH/(gridRows*cell))));
    c.origin=ImVec2(floorf((canvasW-gridCols*cell*c.scale)*0.5f),floorf((canvasH-gridRows*cell*c.scale)*0.5f));

    switch (arcPage) {
      case ARC_PAGE_SONG:
        // a computer keyboard's note keys have nothing to write to here
        curWindow=GUI_WINDOW_NOTHING;
        drawArcSong(c);
        break;
      case ARC_PAGE_PHRASE:
        curWindow=GUI_WINDOW_PATTERN;
        drawArcPhrase(c);
        break;
    }
    drawArcSideStrip(c);
  }
  ImGui::End();
  ImGui::PopStyleColor();
  ImGui::PopStyleVar();
}

void FurnaceGUI::drawArcTitle(const ArcCanvas& c, const char* page, int number, const char* detail) {
  c.box(0,0,gridCols*cell,12,colorPanel);
  c.text(cell,2,page,colorPurple);
  c.text((strlen(page)+2)*cell,2,fmt::sprintf("%.2X",number).c_str(),colorText);
  c.text(12*cell,2,String(detail).substr(0,20).c_str(),colorCyan);
}

void FurnaceGUI::drawArcHint(const ArcCanvas& c, const String& hint) {
  c.box(0,hintY*cell+4,gridCols*cell,12,colorPurple);
  c.text(cell,hintY*cell+6,hint.substr(0,gridCols-2).c_str(),colorBack);
}

// Always there: play state, tempo, what every channel plays, screen map.
void FurnaceGUI::drawArcSideStrip(const ArcCanvas& c) {
  const int x=sideStripX*cell;
  const bool playing=e->isPlaying();
  c.box(x,12,(gridCols-sideStripX)*cell,hintY*cell+4-12,colorPanel);
  c.text(x+4,2,playing?">PLAY":" STOP",playing?colorGreen:colorDim);

  const DivSubSong* sub=e->curSubSong;
  const int bpm=(int)(calcBPM(sub->speeds,sub->hz,sub->virtualTempoN,sub->virtualTempoD)+0.5f);
  c.text(x+4,2*cell,fmt::sprintf("T%d",bpm).c_str(),colorText);

  const int channels=MIN(e->getTotalChannelCount(),18);
  for (int i=0; i<channels; i++) {
    const int y=(listTop+i)*cell;
    const bool current=(i==cursor.xCoarse);
    c.text(x+2,y,String(e->getChannelShortName(i)).substr(0,2).c_str(),current?colorText:colorDim);
    if (e->isChannelMuted(i)) {
      c.text(x+21,y,"MUT",colorRed);
      continue;
    }
    const DivChannelState* state=e->getChanState(i);
    const bool sounding=playing && state!=NULL && state->keyOn && state->note>=0 && state->note<180;
    c.text(x+21,y,sounding?noteName(state->note):"---",sounding?colorGreen:colorShade);
  }

  // the map only shows pages that exist
  const int mapY=25*cell;
  const char* pages[ARC_PAGE_COUNT]={"S","P"};
  for (int i=0; i<ARC_PAGE_COUNT; i++) {
    c.value(x+14+i*(cell+2),mapY,pages[i],colorText,i==arcPage);
  }
}

void FurnaceGUI::drawArcSong(const ArcCanvas& c) {
  const DivSubSong* sub=e->curSubSong;
  const int channels=e->getTotalChannelCount();
  const int firstChannel=MAX(0,MIN(cursor.xCoarse-songChannelsShown/2,channels-songChannelsShown));
  const int shown=MIN(songChannelsShown,channels-firstChannel);
  // one row past the end: B there makes the song longer
  const int firstRow=firstRowShown(arcSongRow,sub->ordersLen+1);

  drawArcTitle(c,"SONG",arcSongRow,e->song.name.c_str());

  for (int i=0; i<shown; i++) {
    const int x=(songChannelsX+i*songChannelWidth)*cell+4;
    if (i%2==0) c.box(x-3,listTop*cell-4,songChannelWidth*cell-1,listRows*cell+4,colorShade);
    c.text(x,2*cell,String(e->getChannelShortName(firstChannel+i)).substr(0,2).c_str(),
      e->isChannelMuted(firstChannel+i)?colorRed:colorCyan);
  }

  for (int line=0; line<listRows; line++) {
    const int row=firstRow+line;
    const int y=(listTop+line)*cell;
    if (row>=DIV_MAX_PATTERNS) break;
    drawRowNumber(c,line,row,4);
    if (e->isPlaying() && row==playOrder) c.playhead(songChannelsX*cell-2,y);
    for (int i=0; i<shown; i++) {
      const int chan=firstChannel+i;
      const bool filled=(row<sub->ordersLen);
      c.value((songChannelsX+i*songChannelWidth)*cell+4,y,
        filled?hexOr(e->curOrders->ord[chan][row],"--").c_str():"--",
        filled?colorText:colorDim,row==arcSongRow && chan==cursor.xCoarse);
    }
  }

  if (arcSongRow>=sub->ordersLen) {
    drawArcHint(c,"B: MAKE THE SONG LONGER");
  } else {
    drawArcHint(c,"HOLD B: CHANGE  B,B: CLONE  C+>: OPEN");
  }
}

void FurnaceGUI::drawArcPhrase(const ArcCanvas& c) {
  const DivSubSong* sub=e->curSubSong;
  const int chan=cursor.xCoarse;
  const int patIndex=e->curOrders->ord[chan][curOrder];
  DivPattern* pat=e->curPat[chan].getPattern(patIndex,false);
  const int effects=e->curPat[chan].effectCols;
  const int cursorEffect=(cursor.xFine-DIV_PAT_FX(0))/2;
  const int firstEffect=MAX(0,cursorEffect-(phraseEffectsShown-1));
  const int firstRow=firstRowShown(cursor.y,sub->patLen);

  drawArcTitle(c,"PHRASE",patIndex,e->getChannelName(chan));

  const int stripTop=listTop*cell-4, stripHeight=listRows*cell+4;
  c.text(phraseNoteX*cell,2*cell,"NOTE",colorDim);
  c.text(phraseInsX*cell,2*cell,"IN",colorDim);
  c.text(phraseVolX*cell,2*cell,"VO",colorDim);
  c.box(phraseInsX*cell-3,stripTop,2*cell+5,stripHeight,colorShade);
  for (int i=0; i<phraseEffectsShown && firstEffect+i<effects; i++) {
    const int x=(phraseEffectX+i*phraseEffectWidth)*cell;
    c.text(x,2*cell,fmt::sprintf("FX%d",firstEffect+i+1).c_str(),colorDim);
    if (i%2==0) c.box(x-3,stripTop,4*cell+5,stripHeight,colorShade);
  }

  const bool playingHere=e->isPlaying() && e->curOrders->ord[chan][playOrder]==patIndex;
  for (int line=0; line<listRows && firstRow+line<sub->patLen; line++) {
    const int row=firstRow+line;
    const int y=(listTop+line)*cell;
    const short* data=pat->newData[row];
    const int selected=(row==cursor.y)?cursor.xFine:-1; // the cursor's column

    drawRowNumber(c,line,row,sub->hilightA);
    if (playingHere && row==oldRow) c.playhead(phraseNoteX*cell-6,y);

    const int note=data[DIV_PAT_NOTE];
    c.value(phraseNoteX*cell,y,note<0?"---":noteName(note),
      note<0?colorDim:(note<180?colorText:colorRed),selected==DIV_PAT_NOTE);
    c.value(phraseInsX*cell,y,hexOr(data[DIV_PAT_INS],"--").c_str(),
      data[DIV_PAT_INS]<0?colorDim:colorCyan,selected==DIV_PAT_INS);
    c.value(phraseVolX*cell,y,hexOr(data[DIV_PAT_VOL],"--").c_str(),
      data[DIV_PAT_VOL]<0?colorDim:colorGreen,selected==DIV_PAT_VOL);
    for (int i=0; i<phraseEffectsShown && firstEffect+i<effects; i++) {
      const int x=(phraseEffectX+i*phraseEffectWidth)*cell;
      const int fx=DIV_PAT_FX(firstEffect+i), fxVal=DIV_PAT_FXVAL(firstEffect+i);
      c.value(x,y,hexOr(data[fx],"--").c_str(),data[fx]<0?colorDim:colorPink,selected==fx);
      c.value(x+2*cell+2,y,hexOr(data[fxVal],"--").c_str(),data[fxVal]<0?colorDim:colorYellow,selected==fxVal);
    }
  }

  drawArcHint(c,arcPhraseHint(pat->newData[cursor.y]));
}

// The bottom line explains what's under the cursor.
String FurnaceGUI::arcPhraseHint(const short* row) {
  const int column=cursor.xFine;
  if (column==DIV_PAT_NOTE) {
    return row[column]<0?"B: NOTE":"HOLD B: L/R NOTE, UP/DOWN OCTAVE";
  }
  if (column==DIV_PAT_INS) {
    const int ins=row[column]<0?curIns:row[column];
    if (ins<0 || ins>=(int)e->song.ins.size()) return "INSTRUMENT";
    return fmt::sprintf("INSTRUMENT %.2X %s",ins,e->song.ins[ins]->name);
  }
  if (column==DIV_PAT_VOL) {
    return fmt::sprintf("VOLUME 00-%.2X",e->getMaxVolumeChan(cursor.xCoarse));
  }
  const int effect=row[DIV_PAT_IS_EFFECT(column)?column:(column-1)];
  if (effect<0) return "EFFECT";
  String description=e->getEffectDesc(effect,cursor.xCoarse,true);
  for (char& i: description) i=toupper((unsigned char)i);
  return description;
}

// --- moving around ------------------------------------------------------------

// The song can get shorter or lose channels: undo, opening another song...
void FurnaceGUI::arcKeepCursorInSong() {
  // the cursor never follows the song here, as in GENMDDJ
  followPattern=false;

  const DivSubSong* sub=e->curSubSong;
  arcSongRow=MAX(0,MIN(arcSongRow,sub->ordersLen));
  curOrder=MIN((int)curOrder,sub->ordersLen-1);
  cursor.xCoarse=MAX(0,MIN(cursor.xCoarse,e->getTotalChannelCount()-1));
  cursor.xFine=MIN(cursor.xFine,2+e->curPat[cursor.xCoarse].effectCols*2);
  cursor.y=MAX(0,MIN(cursor.y,sub->patLen-1));
  cursor.order=curOrder;
}

void FurnaceGUI::arcSelectCursor() {
  cursor.order=curOrder;
  selStart=cursor;
  selEnd=cursor;
  curNibble=0;
  e->setMidiBaseChan(cursor.xCoarse);
}

static int clampTo(int value, int last) {
  return MAX(0,MIN(value,last));
}

void FurnaceGUI::arcMove(int x, int y) {
  arcTapAt=0; // B, move, B isn't a double tap
  if (arcPage==ARC_PAGE_SONG) {
    cursor.xCoarse=clampTo(cursor.xCoarse+x,e->getTotalChannelCount()-1);
    arcSongRow=clampTo(arcSongRow+y,e->curSubSong->ordersLen);
  } else {
    const int patLen=e->curSubSong->patLen;
    cursor.xFine=clampTo(cursor.xFine+x,2+e->curPat[cursor.xCoarse].effectCols*2);
    cursor.y=(cursor.y+y+patLen)%patLen;
  }
  arcSelectCursor();
}

// A + D-pad: the previous or next channel, and phrase (SONG: a page of rows)
void FurnaceGUI::arcFlip(int x, int y) {
  arcTapAt=0;
  cursor.xCoarse=clampTo(cursor.xCoarse+x,e->getTotalChannelCount()-1);
  cursor.xFine=MIN(cursor.xFine,2+e->curPat[cursor.xCoarse].effectCols*2);
  if (arcPage==ARC_PAGE_SONG) {
    arcSongRow=clampTo(arcSongRow+y*16,e->curSubSong->ordersLen);
  } else {
    curOrder=clampTo(curOrder+y,e->curSubSong->ordersLen-1);
  }
  arcSelectCursor();
}

// C + D-pad: from a pattern number to that pattern, and back
void FurnaceGUI::arcChangePage(int x, int y) {
  arcTapAt=0;
  if (arcPage==ARC_PAGE_SONG && x>0 && arcSongRow<e->curSubSong->ordersLen) {
    curOrder=arcSongRow;
    arcPage=ARC_PAGE_PHRASE;
  } else if (arcPage==ARC_PAGE_PHRASE && x<0) {
    arcSongRow=curOrder;
    arcPage=ARC_PAGE_SONG;
  }
  arcSelectCursor();
}

// --- playing ------------------------------------------------------------------

void FurnaceGUI::arcPlayOrStop() {
  if (arcPage==ARC_PAGE_SONG && !e->isPlaying()) {
    curOrder=clampTo(arcSongRow,e->curSubSong->ordersLen-1);
  }
  doAction(GUI_ACTION_PLAY_TOGGLE);
}

void FurnaceGUI::arcPlayFromCursor() {
  if (arcPage==ARC_PAGE_SONG) {
    curOrder=clampTo(arcSongRow,e->curSubSong->ordersLen-1);
    play();
  } else {
    play(cursor.y);
  }
}

// Plays the note at the cursor until B is let go. Silent while the song plays.
void FurnaceGUI::arcPlayNote() {
  arcStopNote();
  const short* row=arcRow();
  const int note=row[DIV_PAT_NOTE];
  if (e->isPlaying() || cursor.xFine>DIV_PAT_INS || note<0 || note>=180) return;

  const int ins=row[DIV_PAT_INS]<0?curIns:row[DIV_PAT_INS];
  e->setMidiBaseChan(cursor.xCoarse);
  e->synchronized([this,ins,note]() {
    e->autoNoteOn(-1,ins,note);
  });
  arcNotePlaying=note;
}

void FurnaceGUI::arcStopNote() {
  if (arcNotePlaying<0) return;
  const int note=arcNotePlaying;
  arcNotePlaying=-1;
  e->synchronized([this,note]() {
    e->autoNoteOff(-1,note);
  });
}

// --- editing ------------------------------------------------------------------

// B: insert on an empty spot, pick up (and listen to) a filled one
void FurnaceGUI::arcInsertOrPick() {
  if (arcPage==ARC_PAGE_SONG) {
    arcTapSong();
  } else {
    arcTapPhrase();
  }
}

// B + D-pad
void FurnaceGUI::arcChange(int small, int big) {
  arcTapAt=0;
  if (arcPage==ARC_PAGE_SONG) {
    if (arcSongRow>=e->curSubSong->ordersLen) return;
    const int now=e->curOrders->ord[cursor.xCoarse][arcSongRow];
    arcSetOrder(clampTo(now+small+big*16,DIV_MAX_PATTERNS-1));
    return;
  }

  const bool isNote=(cursor.xFine==DIV_PAT_NOTE);
  const int amount=small+big*(isNote?12:16);
  const int value=arcRow()[cursor.xFine]+amount;
  // an octave past the end would land on a different note: stay put instead
  if (isNote && (value<0 || value>=180)) return;
  arcSelectCursor();
  OperationMask everything;
  doTranspose(amount,everything);
  arcRemember();
  arcPlayNote();
}

// B held, C: the next B puts it back
void FurnaceGUI::arcCut() {
  arcTapAt=0;
  if (arcPage!=ARC_PAGE_PHRASE) return; // an order always has a pattern
  arcStopNote();
  arcRemember();
  arcSelectCursor();
  doDelete();
}

void FurnaceGUI::arcSetOrder(int pattern) {
  const int chan=cursor.xCoarse, row=arcSongRow;
  prepareUndo(GUI_UNDO_CHANGE_ORDER);
  e->lockSave([this,chan,row,pattern]() {
    e->curOrders->ord[chan][row]=pattern;
  });
  makeUndo(GUI_UNDO_CHANGE_ORDER);
  recalcTimestamps=true;
}

// A pattern this channel doesn't use yet, or -1.
int FurnaceGUI::arcUnusedPattern() {
  const int chan=cursor.xCoarse;
  for (int i=0; i<DIV_MAX_PATTERNS; i++) {
    bool used=false;
    for (int j=0; j<e->curSubSong->ordersLen && !used; j++) {
      used=(e->curOrders->ord[chan][j]==i);
    }
    // a leftover pattern may still have notes in it: leave it alone
    if (!used && (e->curPat[chan].data[i]==NULL || e->curPat[chan].data[i]->isEmpty())) return i;
  }
  return -1;
}

// B past the end: a new row that repeats the last one. B again: a new, empty
// pattern in this channel. B twice on a pattern: a copy to change.
void FurnaceGUI::arcTapSong() {
  const Uint32 now=SDL_GetTicks();
  const bool doubleTap=(arcTapAt!=0 && now-arcTapAt<doubleTapTime);
  arcTapAt=now;

  if (arcSongRow>=e->curSubSong->ordersLen) {
    prepareUndo(GUI_UNDO_CHANGE_ORDER);
    e->addOrder(e->curSubSong->ordersLen-1,true,true);
    makeUndo(GUI_UNDO_CHANGE_ORDER);
    recalcTimestamps=true;
    arcTapMadeRow=true;
    return;
  }
  if (!doubleTap) {
    arcTapMadeRow=false;
    return;
  }

  arcTapAt=0;
  const int copy=arcUnusedPattern();
  if (copy<0) return;
  if (!arcTapMadeRow) {
    const int chan=cursor.xCoarse;
    DivPattern* from=e->curPat[chan].getPattern(e->curOrders->ord[chan][arcSongRow],false);
    DivPattern* to=e->curPat[chan].getPattern(copy,true);
    e->lockSave([from,to]() {
      from->copyOn(to);
    });
  }
  arcSetOrder(copy);
}

short* FurnaceGUI::arcRow() {
  const int chan=cursor.xCoarse;
  return e->curPat[chan].getPattern(e->curOrders->ord[chan][curOrder],true)->newData[cursor.y];
}

// The value B inserts: the last one used in this column, or a sensible first one.
int FurnaceGUI::arcInsertValue(int column) {
  // the current instrument can also be changed elsewhere, so always ask
  if (column==DIV_PAT_INS) return e->song.ins.empty()?-1:MAX(0,curIns);

  if (column==DIV_PAT_VOL) {
    const int maxVol=e->getMaxVolumeChan(cursor.xCoarse);
    return arcLastVolume<0?maxVol:MIN(maxVol,arcLastVolume);
  }
  if (DIV_PAT_IS_EFFECT(column)) return arcLastEffect;
  if (DIV_PAT_IS_EFFECT_VAL(column)) return arcLastEffectValue;
  return arcLastNote;
}

void FurnaceGUI::arcRemember() {
  const int column=cursor.xFine;
  const int value=arcRow()[column];
  if (value<0) return;

  if (column==DIV_PAT_NOTE) {
    arcLastNote=value;
  } else if (column==DIV_PAT_INS) {
    if (value<(int)e->song.ins.size()) curIns=value;
  } else if (column==DIV_PAT_VOL) {
    arcLastVolume=value;
  } else if (DIV_PAT_IS_EFFECT(column)) {
    arcLastEffect=value;
  } else {
    arcLastEffectValue=value;
  }
}

// noteInput() isn't used here: it moves the cursor down after every note.
void FurnaceGUI::arcTapPhrase() {
  arcSelectCursor();
  short* row=arcRow();
  const int column=cursor.xFine;
  if (row[column]<0) {
    const UndoRegion here(curOrder,cursor.xCoarse,cursor.y,curOrder,cursor.xCoarse,cursor.y);
    prepareUndo(GUI_UNDO_PATTERN_EDIT,here);
    row[column]=arcInsertValue(column);
    if (column==DIV_PAT_NOTE && row[column]<180) {
      row[DIV_PAT_INS]=arcInsertValue(DIV_PAT_INS);
    }
    makeUndo(GUI_UNDO_PATTERN_EDIT,here);
  }
  arcRemember();
  arcPlayNote();
}
