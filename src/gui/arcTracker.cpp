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
// This file has what all pages share (colors, the grid, moving around, copying,
// playing) and the two pages where the song is written:
//
//   SONG    the orders: a pattern number per channel
//   PHRASE  one channel's pattern
//
// The others:
//
//   arcPages.cpp       INSTR, MACRO, and pages made of fields
//   arcProject.cpp     PROJECT: name, speed, chips
//   arcSounds.cpp      SAMPLE, WAVE
//   arcSoundFiles.cpp  OPEN and SAVE on INSTR, SAMPLE and WAVE
//   arcFiles.cpp       FILES: songs, backups, exporting, every list of files
//   arcTools.cpp       GROOVE, HELP, OPTIONS, SCOPE
//   arcOutput.cpp      OPTIONS: speaker or Bluetooth
//   arcOther.cpp       OPTIONS > OTHER: levels, registers, memory...
//   arcMenus.cpp       menus over a page: closing Furnace, warnings and errors
//   arcWatch.cpp       the sound log, which runs beside all of it

#include "arcTracker.h"
#include "imgui_internal.h"
#include <cctype>

// Page layout, in characters
static const int songChannelsX=3, songChannelWidth=3, songChannelsShown=10;
static const int phraseNoteX=4, phraseInsX=9, phraseVolX=12;
static const int phraseEffectX=15, phraseEffectWidth=5, phraseEffectsShown=4;

static const int hintWidth=gridCols-2; // characters that fit in the bottom line
static const Uint32 hintWait=5000; // ms before a longer one scrolls, and before it starts over
static const Uint32 hintStep=120; // ms per character
static const Uint32 messageTime=2000; // ms
static const Uint32 questionTime=3000; // ms to press B again after "SURE?"

// Two hexadecimal digits, or "empty" for a value below 0 (nothing there).
String arcHexOr(int value, const char* empty) {
  return value<0?String(empty):fmt::sprintf("%.2X",value);
}

// The font has no lowercase, as on GENMDDJ.
String arcUpperCase(String text) {
  for (char& i: text) i=toupper((unsigned char)i);
  return text;
}

// Mostly for the endings of files.
bool arcEndsWith(const String& text, const String& end) {
  return text.size()>=end.size() && text.compare(text.size()-end.size(),end.size(),end)==0;
}

// --- colors -------------------------------------------------------------------

static const ArcPalette dracula={
  "DRACULA",
  IM_COL32(0x28,0x2a,0x36,255), // back
  IM_COL32(0x21,0x22,0x2c,255), // panel
  IM_COL32(0x34,0x37,0x46,255), // shade
  IM_COL32(0x54,0x49,0x72,255), // block (marked for copying)
  IM_COL32(0xf8,0xf8,0xf2,255), // text
  IM_COL32(0x62,0x72,0xa4,255), // dim
  IM_COL32(0x8b,0xe9,0xfd,255), // cyan
  IM_COL32(0x50,0xfa,0x7b,255), // green
  IM_COL32(0xff,0xb8,0x6c,255), // orange
  IM_COL32(0xff,0x79,0xc6,255), // pink
  IM_COL32(0xbd,0x93,0xf9,255), // purple
  IM_COL32(0xff,0x55,0x55,255), // red
  IM_COL32(0xf1,0xfa,0x8c,255) // yellow
};
ArcPalette arcColors=dracula;

// GENMDDJ's color schemes: a background and a text color each.
struct TwoColors {
  const char* name;
  ImU32 back, text;
};
static const TwoColors genmddjColors[]={
  {"BLACK", IM_COL32(0x00,0x00,0x00,255), IM_COL32(0xee,0xee,0xee,255)},
  {"WHITE", IM_COL32(0xee,0xee,0xee,255), IM_COL32(0x00,0x00,0x00,255)},
  {"KIDD",  IM_COL32(0x00,0x44,0xee,255), IM_COL32(0xee,0xee,0x00,255)},
  {"AMBER", IM_COL32(0x22,0x00,0x00,255), IM_COL32(0xee,0xaa,0x00,255)},
  {"CYAN",  IM_COL32(0x00,0x00,0x44,255), IM_COL32(0x00,0xee,0xee,255)},
  {"PINK",  IM_COL32(0x44,0x00,0x44,255), IM_COL32(0xee,0x00,0xee,255)},
  {"NEON",  IM_COL32(0x44,0xaa,0xee,255), IM_COL32(0xee,0x00,0xaa,255)},
  {"MINT",  IM_COL32(0x00,0x44,0x44,255), IM_COL32(0x44,0xee,0xaa,255)}
};

// Dracula and the ones from GENMDDJ.
int arcPaletteCount() {
  return 1+(int)(sizeof(genmddjColors)/sizeof(genmddjColors[0]));
}

// The shades in between are mixed from the two.
static ArcPalette fromTwoColors(const TwoColors& from) {
  const ImVec4 back=ImGui::ColorConvertU32ToFloat4(from.back);
  const ImVec4 text=ImGui::ColorConvertU32ToFloat4(from.text);
  const auto mix=[&](float amount) {
    return ImGui::ColorConvertFloat4ToU32(ImLerp(back,text,amount));
  };
  const ImU32 full=from.text;
  return {from.name, from.back,mix(0.06f),mix(0.15f),mix(0.35f),full,mix(0.55f), full,full,full,full,full,full,full};
}

// 0 is Dracula; so is anything that doesn't exist.
void arcUsePalette(int which) {
  arcColors=(which<=0 || which>=arcPaletteCount())?dracula:fromTwoColors(genmddjColors[which-1]);
}

// --- drawing ------------------------------------------------------------------

// All characters in one picture, which the graphics chip then copies from.
FurnaceGUITexture* FurnaceGUI::arcFontTexture() {
  if (arcFontTex!=NULL && rend->isTextureValid(arcFontTex)) return arcFontTex;

  const int width=fontTexCols*cell, height=fontTexRows*cell;
  arcFontTex=rend->createTexture(false,width,height,false,GUI_TEXFORMAT_ABGR32);
  if (arcFontTex==NULL) return NULL;
  // white, and see-through where there is no dot: text gets its color when it is drawn
  std::vector<unsigned int> pixels(width*height,0x00ffffff);
  for (int glyph=0; glyph<ARC_FONT_COUNT; glyph++) {
    const int left=(glyph%fontTexCols)*cell, top=(glyph/fontTexCols)*cell;
    for (int y=0; y<cell; y++) {
      for (int x=0; x<cell; x++) {
        // a byte per row of a character, the leftmost dot in the highest bit
        if (arcFont[glyph][y]&(0x80>>x)) pixels[(top+y)*width+left+x]=0xffffffff;
      }
    }
  }
  rend->updateTexture(arcFontTex,pixels.data(),width*4);
  return arcFontTex;
}

// The first row to show so the cursor stays in the middle of a long list.
int arcFirstRowShown(int cursorRow, int rowCount, int rowsShown) {
  return MAX(0,MIN(cursorRow-rowsShown/2,rowCount-rowsShown));
}

// Row numbers, shaded every other beat as in LSDJ.
void arcDrawRowNumber(const ArcCanvas& c, int line, int row, int rowsPerBeat) {
  const int y=(listTop+line)*cell;
  const bool shaded=((row/MAX(1,rowsPerBeat))%2)==0;
  if (shaded) c.box(3,y-1,18,cell+1,arcColors.orange);
  c.text(4,y,fmt::sprintf("%.2X",row).c_str(),shaded?arcColors.back:arcColors.text);
}

// Once per frame: everything on screen. The grid is scaled by a whole number and
// centered, so on the ARC-D (640x480) one dot is exactly 2x2 pixels.
void FurnaceGUI::drawArcTracker() {
  FurnaceGUITexture* fontTex=arcFontTexture();
  if (fontTex==NULL) return;
  arcKeepCursorInSong();
  arcUsePalette(arcPalette);

  ImGui::SetNextWindowPos(ImVec2(0.0f,0.0f));
  ImGui::SetNextWindowSize(ImVec2(canvasW,canvasH));
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,ImVec2(0.0f,0.0f));
  ImGui::PushStyleColor(ImGuiCol_WindowBg,arcColors.back);
  // one window as large as the screen, with nothing of its own on it
  const ImGuiWindowFlags flags=
    ImGuiWindowFlags_NoDecoration|
    ImGuiWindowFlags_NoMove|
    ImGuiWindowFlags_NoNav|
    ImGuiWindowFlags_NoDocking|
    ImGuiWindowFlags_NoSavedSettings|
    ImGuiWindowFlags_NoBringToFrontOnFocus;
  if (ImGui::Begin("ArcTracker",NULL,flags)) {
    // as large as fits in whole steps, so the pixels stay sharp, and in the middle
    ArcCanvas c;
    c.dl=ImGui::GetWindowDrawList();
    c.font=rend->getTextureID(fontTex);
    c.uvScale=ImVec2(rend->getTextureU(fontTex),rend->getTextureV(fontTex));
    c.scale=MAX(1.0f,floorf(MIN((float)canvasW/(gridCols*cell),(float)canvasH/(gridRows*cell))));
    c.origin=ImVec2(floorf((canvasW-gridCols*cell*c.scale)*0.5f),floorf((canvasH-gridRows*cell*c.scale)*0.5f));

    // the page, what's always there, and a menu over both. Furnace's own actions, such
    // as undo, go by which of its windows is in front
    const ArcPageSpec& page=arcPageSpec(arcPage);
    curWindow=page.window;
    (this->*page.draw)(c);
    arcRecordInstrumentUndo();
    drawArcSideStrip(c);
    if (arcMenuIsOpen() && !arcShowsOther()) drawArcMenu(c);
    drawArcHint(c);
  }
  ImGui::End();
  ImGui::PopStyleColor();
  ImGui::PopStyleVar();
}

// The top line: the page, which one of them, and its name.
void FurnaceGUI::drawArcTitle(const ArcCanvas& c, const char* page, const String& number, const String& detail) {
  c.box(0,0,gridCols*cell,12,arcColors.panel);
  c.text(cell,2,page,arcColors.purple);
  c.text((strlen(page)+2)*cell,2,number.c_str(),arcColors.text);
  c.text(12*cell,2,detail.substr(0,20).c_str(),arcColors.cyan);
}

// The part of the bottom line to show now. One that's too long waits, scrolls to its end,
// waits again and starts over (Joey, 2027-01-01). So does one that just changed.
String FurnaceGUI::arcScrolledHint(const String& hint) {
  const Uint32 now=SDL_GetTicks();
  if (hint!=arcHintShown) {
    arcHintShown=hint;
    arcHintSince=now;
  }
  const int hidden=(int)hint.size()-hintWidth; // how many characters don't fit
  if (hidden<=0) return hint;

  const Uint32 oneRound=hintWait+hidden*hintStep+hintWait;
  const Uint32 time=(now-arcHintSince)%oneRound;
  const int scrolled=(time<hintWait)?0:arcClamp((time-hintWait)/hintStep,hidden);
  if (scrolled>0 && scrolled<hidden) WAKE_UP; // no power-saving sleep while it moves
  return hint.substr(scrolled,hintWidth);
}

// A list of buttons, without the ones that were already named.
static String withoutRepeats(const String& named, const String& buttons) {
  const String gap="   ";
  String left;
  size_t start=0;
  while (start<buttons.size()) {
    const size_t end=MIN(buttons.find(gap,start),buttons.size());
    const String button=buttons.substr(start,end-start);
    if (!button.empty() && (named+left).find(button)==String::npos) left+=gap+button;
    start=end+gap.size();
  }
  return left;
}

// What goes behind a page's hint: all the other buttons that do something here. First the
// page's own, then what works everywhere. No secret presses (Joey, 2027-01-01).
String FurnaceGUI::arcOtherButtons() {
  // something over the page gets all the buttons
  if (arcShowsOther()) return "   UP/DOWN: ONE LINE   LEFT/RIGHT: HALF A PAGE";
  if (arcMenuIsOpen()) return "   UP/DOWN: MOVE   A: GO BACK";
  if (arcPage==ARC_PAGE_FILES) {
    if (arcFilesMenu) return "   UP/DOWN: MOVE   HOLD C, TAP B: CLOSE THE MENU";
    if (arcSavingAs || arcRenaming) return "   UP/DOWN: CANCEL";
  }

  const ArcPageSpec& page=arcPageSpec(arcPage);
  const bool hasBlocks=(arcPage==ARC_PAGE_SONG || arcPage==ARC_PAGE_PHRASE || arcPage==ARC_PAGE_MACRO);
  String buttons=String("   ")+page.buttons;
  if (hasBlocks) buttons+="   HOLD A, TAP B: MARK A BLOCK   HOLD B, TAP A: COPY   C,C: PASTE";
  if (arcEditedText()!=NULL) buttons+="   HOLD B, TAP C: DELETE   HOLD A, TAP B: MARK LETTERS";
  buttons+="   HOLD C + D-PAD: OTHER PAGES   START: PLAY, STOP";
  if (arcPage!=ARC_PAGE_FILES) buttons+="   HOLD C, TAP B: PLAY FROM HERE"; // there, it's the menu
  buttons+="   X: MUTE   Y: SOLO   Z: ALL ON";
  if (page.hasUndo) buttons+="   L2: UNDO   R2: REDO";
  buttons+="   F, BY THE VOLUME: CLOSE FURNACE";
  return withoutRepeats(arcPageHint,buttons);
}

// Every page says what belongs in the bottom line. A menu over it comes later, and wins.
void FurnaceGUI::arcSetHint(const String& hint) {
  arcPageHint=hint;
}

// The bottom line. A message ("SAVED") replaces the hint for a moment.
void FurnaceGUI::drawArcHint(const ArcCanvas& c) {
  if (drawArcBackup(c)) return;
  const bool showMessage=(arcMessage!="" && !SDL_TICKS_PASSED(SDL_GetTicks(),arcMessageUntil));
  String hint=arcPageHint+arcOtherButtons();
  if (gamepadHeld[ARC_B] && arcEditedText()!=NULL) hint="LEFT/RIGHT, UP/DOWN   TAP C: DELETE";
  if (arcBlock) hint=arcBlockHint();
  if (arcSampleTool>=0) hint=arcSampleToolHint();
  if (showMessage) hint=arcMessage;
  c.box(0,hintY*cell+4,gridCols*cell,12,arcColors.purple);
  c.text(cell,hintY*cell+6,arcScrolledHint(hint).c_str(),arcColors.back);
}

// Shows a message in the bottom line for a moment.
void FurnaceGUI::arcSay(const String& message) {
  arcMessage=message;
  arcMessageUntil=SDL_GetTicks()+messageTime;
}

// For something that can't be undone: false and the question the first time,
// true if B comes again while it's shown.
bool FurnaceGUI::arcAskTwice(const String& question) {
  const bool sure=(arcQuestionUntil!=0 && !SDL_TICKS_PASSED(SDL_GetTicks(),arcQuestionUntil));
  arcClearMessage();
  if (!sure) {
    arcSay(question);
    arcMessageUntil=arcQuestionUntil=SDL_GetTicks()+questionTime;
  }
  return sure;
}

// Moving on: back to the hint for what's under the cursor now. An unanswered
// question is cancelled.
void FurnaceGUI::arcClearMessage() {
  arcMessage="";
  arcQuestionUntil=0;
}

// Every page, in the order of ArcPages. Columns and rows are the screen map.
const ArcPageSpec& FurnaceGUI::arcPageSpec(int page) {
  static const ArcPageSpec specs[ARC_PAGE_COUNT]={
    {ARC_PAGE_PROJECT, 0, 0, "P", GUI_WINDOW_NOTHING, false, &FurnaceGUI::drawArcProject,
      "HOLD B: CHANGE   B: PRESS A BUTTON"},
    {ARC_PAGE_GROOVE,  1, 0, "G", GUI_WINDOW_NOTHING, false, &FurnaceGUI::drawArcGroove,
      "HOLD B: CHANGE   B,B: USE THIS GROOVE   HOLD B, TAP C: END HERE, ON ROW 00: REMOVE"},
    {ARC_PAGE_HELP,    2, 0, "H", GUI_WINDOW_NOTHING, false, &FurnaceGUI::drawArcHelp,
      "HOLD A + LEFT/RIGHT: EFFECTS OR BUTTONS   HOLD A + UP/DOWN: 16 ROWS"},
    {ARC_PAGE_OPTIONS, 3, 0, "O", GUI_WINDOW_NOTHING, false, &FurnaceGUI::drawArcOptions,
      "HOLD B: CHANGE   B: PRESS A BUTTON"},
    {ARC_PAGE_SONG,    0, 1, "S", GUI_WINDOW_NOTHING, true, &FurnaceGUI::drawArcSong,
      "HOLD A, TAP START: DELETE ROW   HOLD C, TAP START: INSERT THE COPY   HOLD B: CHANGE   HOLD A + D-PAD: CHANNEL, 16 ROWS"},
    {ARC_PAGE_PHRASE,  1, 1, "P", GUI_WINDOW_PATTERN, true, &FurnaceGUI::drawArcPhrase,
      "HOLD A + D-PAD: CHANNEL, PATTERN"},
    {ARC_PAGE_INSTR,   2, 1, "I", GUI_WINDOW_INS_EDIT, true, &FurnaceGUI::drawArcInstr,
      "B: LISTEN   HOLD B: CHANGE   HOLD A + D-PAD: OTHER INSTRUMENT"},
    {ARC_PAGE_MACRO,   3, 1, "M", GUI_WINDOW_INS_EDIT, true, &FurnaceGUI::drawArcMacro,
      "HOLD B: CHANGE   HOLD A + LEFT/RIGHT: OTHER INSTRUMENT   HOLD A + UP/DOWN: 16 ROWS"},
    {ARC_PAGE_FILES,   0, 2, "F", GUI_WINDOW_NOTHING, false, &FurnaceGUI::drawArcFiles,
      "HOLD A + UP/DOWN: 16 ROWS"},
    {ARC_PAGE_SCOPE,   1, 2, "S", GUI_WINDOW_NOTHING, false, &FurnaceGUI::drawArcScope,
      "D-PAD: CHOOSE A CHANNEL"},
    {ARC_PAGE_SAMPLE,  2, 2, "S", GUI_WINDOW_SAMPLE_EDIT, true, &FurnaceGUI::drawArcSample,
      "B: LISTEN   HOLD B: CHANGE   HOLD A + D-PAD: OTHER SAMPLE"},
    {ARC_PAGE_WAVE,    3, 2, "W", GUI_WINDOW_NOTHING, false, &FurnaceGUI::drawArcWave,
      "B: LISTEN   HOLD B, TAP C: READY-MADE SHAPES   HOLD A + D-PAD: OTHER WAVE"}
  };
  return specs[page];
}

// Two letters for a channel. The Virtual Boy's are called CH1, CH2...: the number says
// more than the H.
String FurnaceGUI::arcChannelLabel(int chan) {
  const String name=e->getChannelShortName(chan);
  if (name.size()>2 && isdigit((unsigned char)name.back())) return name.substr(0,1)+name.back();
  return name.substr(0,2);
}

// Always there: play state, tempo, what every channel plays, screen map.
void FurnaceGUI::drawArcSideStrip(const ArcCanvas& c) {
  const int x=sideStripX*cell;
  const bool playing=e->isPlaying();
  c.box(x,12,(gridCols-sideStripX)*cell,hintY*cell+4-12,arcColors.panel);
  c.text(x+4,2,playing?">PLAY":" STOP",playing?arcColors.green:arcColors.dim);

  // how fast, in beats per minute
  const DivSubSong* sub=e->curSubSong;
  const int bpm=(int)(calcBPM(sub->speeds,sub->hz,sub->virtualTempoN,sub->virtualTempoD)+0.5f);
  c.text(x+4,2*cell,fmt::sprintf("T%d",bpm).c_str(),arcColors.text);

  // the note that every channel plays right now
  const int channels=MIN(e->getTotalChannelCount(),18);
  for (int i=0; i<channels; i++) {
    const int y=(listTop+i)*cell;
    const bool current=(i==cursor.xCoarse);
    c.text(x+2,y,arcChannelLabel(i).c_str(),current?arcColors.text:arcColors.dim);
    if (e->isChannelMuted(i)) {
      c.text(x+21,y,"MUT",arcColors.red);
      continue;
    }
    const DivChannelState* state=e->getChanState(i);
    const bool sounding=playing && state!=NULL && state->keyOn && state->note>=0 && state->note<arcNoteCount;
    c.text(x+21,y,sounding?noteName(state->note):"---",sounding?arcColors.green:arcColors.shade);
  }

  // the map of all screens, a letter each: C + D-pad moves on it
  for (int page=0; page<ARC_PAGE_COUNT; page++) {
    const ArcPageSpec& i=arcPageSpec(page);
    c.value(x+5+i.column*(cell+2),24*cell+4+i.row*(cell+2),i.letter,arcColors.dim,page==arcPage);
  }
}

// A column per channel, a row per order.
void FurnaceGUI::drawArcSong(const ArcCanvas& c) {
  const DivSubSong* sub=e->curSubSong;
  const int channels=e->getTotalChannelCount();
  const int firstChannel=MAX(0,MIN(cursor.xCoarse-songChannelsShown/2,channels-songChannelsShown));
  const int shown=MIN(songChannelsShown,channels-firstChannel);
  // one row past the end: B there makes the song longer
  const int firstRow=arcFirstRowShown(arcSongRow,sub->ordersLen+1);

  drawArcTitle(c,"SONG",arcHexOr(arcSongRow,""),e->song.name);

  for (int i=0; i<shown; i++) {
    // every other channel is shaded, to tell the columns apart
    const int x=(songChannelsX+i*songChannelWidth)*cell+4;
    if (i%2==0) c.box(x-3,listTop*cell-4,songChannelWidth*cell-1,listRows*cell+4,arcColors.shade);
    c.text(x,2*cell,arcChannelLabel(firstChannel+i).c_str(),
      e->isChannelMuted(firstChannel+i)?arcColors.red:arcColors.cyan);
  }

  // the pattern numbers
  for (int line=0; line<listRows; line++) {
    const int row=firstRow+line;
    const int y=(listTop+line)*cell;
    if (row>=DIV_MAX_PATTERNS) break;
    arcDrawRowNumber(c,line,row,4);
    // where the song is now
    if (e->isPlaying() && row==playOrder) c.playhead(songChannelsX*cell-2,y);
    for (int i=0; i<shown; i++) {
      const int chan=firstChannel+i;
      const bool filled=(row<sub->ordersLen);
      if (arcInBlock(chan,row)) c.box((songChannelsX+i*songChannelWidth)*cell+1,y-1,songChannelWidth*cell-1,cell,arcColors.block);
      c.value((songChannelsX+i*songChannelWidth)*cell+4,y,
        filled?arcHexOr(e->curOrders->ord[chan][row],"--").c_str():"--",
        filled?arcColors.text:arcColors.dim,row==arcSongRow && chan==cursor.xCoarse);
    }
  }

  if (arcSongRow>=sub->ordersLen) {
    arcSetHint("B: MAKE THE SONG LONGER");
  } else {
    arcSetHint("HOLD B, TAP C: NEW PATTERN  B,B: CLONE");
  }
}

// One channel's pattern: note, instrument, volume and effects.
void FurnaceGUI::drawArcPhrase(const ArcCanvas& c) {
  const DivSubSong* sub=e->curSubSong;
  const int chan=cursor.xCoarse;
  const int patIndex=e->curOrders->ord[chan][curOrder];
  DivPattern* pat=e->curPat[chan].getPattern(patIndex,false);
  // a channel can have more effects than fit: they scroll with the cursor
  const int effects=e->curPat[chan].effectCols;
  const int cursorEffect=arcPastEffects?effects:((cursor.xFine-DIV_PAT_FX(0))/2);
  const int firstEffect=MAX(0,cursorEffect-(phraseEffectsShown-1));
  const int firstRow=arcFirstRowShown(cursor.y,sub->patLen);

  drawArcTitle(c,"PHRASE",arcHexOr(patIndex,""),e->getChannelName(chan));

  // headings, and shades behind every other column
  const int stripTop=listTop*cell-4, stripHeight=listRows*cell+4;
  c.text(phraseNoteX*cell,2*cell,"NOTE",arcColors.dim);
  c.text(phraseInsX*cell,2*cell,"IN",arcColors.dim);
  c.text(phraseVolX*cell,2*cell,"VO",arcColors.dim);
  c.box(phraseInsX*cell-3,stripTop,2*cell+5,stripHeight,arcColors.shade);
  for (int i=0; i<phraseEffectsShown && firstEffect+i<effects; i++) {
    const int x=(phraseEffectX+i*phraseEffectWidth)*cell;
    c.text(x,2*cell,fmt::sprintf("FX%d",firstEffect+i+1).c_str(),arcColors.dim);
    if (i%2==0) c.box(x-3,stripTop,4*cell+5,stripHeight,arcColors.shade);
  }
  // behind the last effect, if there's room: where B adds another one
  const int plusX=(phraseEffectX+(effects-firstEffect)*phraseEffectWidth)*cell;
  const bool showPlus=(effects<DIV_MAX_EFFECTS && effects-firstEffect<phraseEffectsShown);
  if (showPlus) c.text(plusX,2*cell,"+FX",arcColors.dim);

  // the same pattern can be in the song several times: this counts for all of them
  const bool playingHere=e->isPlaying() && e->curOrders->ord[chan][playOrder]==patIndex;
  for (int line=0; line<listRows && firstRow+line<sub->patLen; line++) {
    const int row=firstRow+line;
    const int y=(listTop+line)*cell;
    const short* data=pat->newData[row];
    const bool isCursorRow=(row==cursor.y);
    const int selected=(isCursorRow && !arcPastEffects)?cursor.xFine:-1; // the cursor's column
    if (isCursorRow && arcPastEffects) c.value(plusX,y,"+",arcColors.dim,true);

    arcDrawRowNumber(c,line,row,sub->hilightA);
    if (playingHere && row==oldRow) c.playhead(phraseNoteX*cell-6,y);

    // marked with A + B: a block of color behind it
    const auto blockBehind=[&](int column, int x, int width) {
      if (arcInBlock(column,row)) c.box(x-1,y-1,width,cell,arcColors.block);
    };
    blockBehind(DIV_PAT_NOTE,phraseNoteX*cell,3*cell+2);
    blockBehind(DIV_PAT_INS,phraseInsX*cell,2*cell+2);
    blockBehind(DIV_PAT_VOL,phraseVolX*cell,2*cell+2);

    // empty ones are dim
    const int note=data[DIV_PAT_NOTE];
    ImU32 noteColor=arcColors.text;
    if (note<0) noteColor=arcColors.dim;
    if (note>=arcNoteCount) noteColor=arcColors.red; // OFF and the like
    c.value(phraseNoteX*cell,y,note<0?"---":noteName(note),noteColor,selected==DIV_PAT_NOTE);
    c.value(phraseInsX*cell,y,arcHexOr(data[DIV_PAT_INS],"--").c_str(),
      data[DIV_PAT_INS]<0?arcColors.dim:arcColors.cyan,selected==DIV_PAT_INS);
    c.value(phraseVolX*cell,y,arcHexOr(data[DIV_PAT_VOL],"--").c_str(),
      data[DIV_PAT_VOL]<0?arcColors.dim:arcColors.green,selected==DIV_PAT_VOL);
    for (int i=0; i<phraseEffectsShown && firstEffect+i<effects; i++) {
      const int x=(phraseEffectX+i*phraseEffectWidth)*cell;
      // an effect is two numbers: which one, and how much
      const int fx=DIV_PAT_FX(firstEffect+i), fxVal=DIV_PAT_FXVAL(firstEffect+i);
      blockBehind(fx,x,2*cell+2);
      blockBehind(fxVal,x+2*cell+2,2*cell+2);
      c.value(x,y,arcHexOr(data[fx],"--").c_str(),data[fx]<0?arcColors.dim:arcColors.pink,selected==fx);
      c.value(x+2*cell+2,y,arcHexOr(data[fxVal],"--").c_str(),data[fxVal]<0?arcColors.dim:arcColors.yellow,selected==fxVal);
    }
  }

  arcSetHint(arcPhraseHint(pat->newData[cursor.y]));
}

// For everything in a phrase except notes.
static const char* const cellHint="   HOLD B: CHANGE   HOLD B, TAP C: CUT";

// The bottom line explains what's under the cursor.
String FurnaceGUI::arcPhraseHint(const short* row) {
  const int column=cursor.xFine;
  if (arcPastEffects) return "B: ADD AN FX COLUMN   HOLD B, TAP C: REMOVE THE LAST ONE";
  if (column==DIV_PAT_NOTE) {
    if (row[column]>=0) return "HOLD B: PITCH  HOLD B, TAP C: CUT";
    // B still down here means the note was just cut
    return gamepadHeld[ARC_B]?"TAP C AGAIN: NOTE OFF":"B: NOTE   HOLD B, TAP C,C: NOTE OFF";
  }
  // the name of the instrument; without a number here, of the one B would put in
  if (column==DIV_PAT_INS) {
    const int ins=row[column]<0?arcFittingInstrument():row[column];
    if (ins<0 || ins>=(int)e->song.ins.size()) return "INSTRUMENT   B,B: NEW ONE";
    if (!arcInstrumentFits(ins)) return fmt::sprintf("INS %.2X IS FOR OTHER CHANNELS  B,B: NEW",ins);
    return fmt::sprintf("INS %.2X %s  B,B: NEW",ins,e->song.ins[ins]->name.substr(0,20))+cellHint;
  }
  if (column==DIV_PAT_VOL) {
    return fmt::sprintf("VOLUME 00-%.2X",e->getMaxVolumeChan(cursor.xCoarse))+cellHint;
  }
  // on an effect or its value: what the effect does
  const int effect=row[DIV_PAT_IS_EFFECT(column)?column:(column-1)];
  if (effect<0) return "B: EFFECT   HELP LISTS THEM ALL   RIGHT OF THE LAST ONE: ADD AN FX COLUMN";
  return arcUpperCase(e->getEffectDesc(effect,cursor.xCoarse,true))+cellHint;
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
  if (arcPage!=ARC_PAGE_PHRASE) arcPastEffects=false;
}

// Tells Furnace that only the cursor is selected, for its undo, copy and transpose.
void FurnaceGUI::arcSelectCursor() {
  cursor.order=curOrder;
  selStart=cursor;
  selEnd=cursor;
  curNibble=0;
  e->setMidiBaseChan(cursor.xCoarse);
}

// From 0 to "last". Also right for an empty list, where last is -1.
int arcClamp(int value, int last) {
  return MAX(0,MIN(value,last));
}

// The D-pad alone. In a phrase, it goes around from the last row to the first.
void FurnaceGUI::arcMove(int x, int y) {
  arcTapAt=0; // B, move, B isn't a double tap
  arcClearMessage();
  arcBlockGrows=0; // stretched by hand: from now on, B copies it
  // marking letters: the cursor stays in the name
  const String* name=arcBlock?arcEditedText():NULL;
  if (name!=NULL) {
    arcLetter=arcClamp(arcLetter+x,(int)name->size()-1);
    return;
  }
  switch (arcPage) {
    case ARC_PAGE_SONG:
      cursor.xCoarse=arcClamp(cursor.xCoarse+x,e->getTotalChannelCount()-1);
      // one row past the end is allowed, for making the song longer; a block has to stay
      // inside the song
      arcSongRow=arcClamp(arcSongRow+y,e->curSubSong->ordersLen-(arcBlock?1:0));
      break;
    case ARC_PAGE_PHRASE: {
      const int patLen=e->curSubSong->patLen;
      // note, instrument and volume are 0 to 2, then two columns per effect
      const int effects=e->curPat[cursor.xCoarse].effectCols;
      const int lastColumn=2+effects*2;
      // behind those is the +. Furnace doesn't know it: for its cursor, that's the last column
      const bool ontoPlus=(x>0 && cursor.xFine==lastColumn && effects<DIV_MAX_EFFECTS && !arcBlock);
      if (!arcPastEffects) cursor.xFine=arcClamp(cursor.xFine+x,lastColumn);
      if (x!=0) arcPastEffects=ontoPlus;
      cursor.y=arcBlock?arcClamp(cursor.y+y,patLen-1):((cursor.y+y+patLen)%patLen);
      break;
    }
    case ARC_PAGE_MACRO:
      arcMoveMacro(x,y);
      break;
    case ARC_PAGE_FILES:
      arcMoveFiles(y);
      break;
    case ARC_PAGE_GROOVE:
      arcMoveGroove(x,y);
      break;
    case ARC_PAGE_HELP:
      arcMoveHelp(y);
      break;
    case ARC_PAGE_SCOPE:
      arcMoveScope(x,y);
      break;
    default:
      arcMoveField(x,y);
      break;
  }
  arcSelectCursor();
}

// A + D-pad: the previous or next channel, and phrase (long lists: a page)
void FurnaceGUI::arcFlip(int x, int y) {
  const int pageRows=16;
  arcTapAt=0;
  arcClearMessage();
  switch (arcPage) {
    // screens about one thing: the previous or next instrument, sample or wave
    case ARC_PAGE_INSTR:
      setCurIns(arcClamp(curIns+x+y,(int)e->song.ins.size()-1));
      return;
    case ARC_PAGE_MACRO:
      if (x!=0) setCurIns(arcClamp(curIns+x,(int)e->song.ins.size()-1));
      arcMoveMacro(0,y*pageRows);
      return;
    // lists: a page up or down
    case ARC_PAGE_FILES:
      arcMoveFiles(y*pageRows);
      return;
    case ARC_PAGE_HELP:
      if (x!=0) arcHelpButtons=!arcHelpButtons; // its other half
      arcMoveHelp(y*pageRows);
      return;
    case ARC_PAGE_SAMPLE:
      arcSelectSample(curSample+x+y);
      return;
    case ARC_PAGE_WAVE:
      arcSelectWave(curWave+x+y);
      return;
    case ARC_PAGE_SONG:
    case ARC_PAGE_PHRASE:
      break;
    default:
      return;
  }
  // SONG and PHRASE: the channel next to it. That one may have fewer effects
  if (x!=0) arcPastEffects=false;
  cursor.xCoarse=arcClamp(cursor.xCoarse+x,e->getTotalChannelCount()-1);
  cursor.xFine=MIN(cursor.xFine,2+e->curPat[cursor.xCoarse].effectCols*2);
  // up and down: a page of SONG, or the phrase before or after this one
  if (arcPage==ARC_PAGE_SONG) {
    arcSongRow=arcClamp(arcSongRow+y*pageRows,e->curSubSong->ordersLen);
  } else {
    curOrder=arcClamp(curOrder+y,e->curSubSong->ordersLen-1);
  }
  arcSelectCursor();
}

// C + D-pad: moves over the screen map. It follows the cursor: from a pattern
// number to that pattern, from a note to its instrument.
void FurnaceGUI::arcChangePage(int x, int y) {
  arcTapAt=0;
  // the screen that lies in that direction, if there is one
  const ArcPageSpec& from=arcPageSpec(arcPage);
  const ArcPageSpec* to=NULL;
  for (int i=0; i<ARC_PAGE_COUNT; i++) {
    const ArcPageSpec& page=arcPageSpec(i);
    if (page.column==from.column+x && page.row==from.row+y) to=&page;
  }
  if (to==NULL) return;
  arcClearMessage();

  // take along where the cursor was
  if (arcPage==ARC_PAGE_SONG && to->page==ARC_PAGE_PHRASE) {
    curOrder=arcClamp(arcSongRow,e->curSubSong->ordersLen-1);
  } else if (arcPage==ARC_PAGE_PHRASE && to->page==ARC_PAGE_SONG) {
    arcSongRow=curOrder;
  } else if (arcPage==ARC_PAGE_PHRASE && to->page==ARC_PAGE_INSTR) {
    const int ins=arcRow()[DIV_PAT_INS];
    if (ins>=0 && ins<(int)e->song.ins.size()) setCurIns(ins);
  }
  // some screens have something to do when they close or open
  if (arcPage==ARC_PAGE_OPTIONS) arcSaveOptions();
  if (to->page==ARC_PAGE_FILES) arcShowFiles(ARC_FILES_SONGS);
  if (to->page==ARC_PAGE_HELP) arcFindHelp();
  if (to->page==ARC_PAGE_OPTIONS) arcAskSoundOutput("");
  arcPage=to->page;
  arcSelectCursor();
}

// --- blocks, copy and paste -----------------------------------------------------

// Where the cursor is on SONG, PHRASE or MACRO: each keeps it in its own place. On the
// other pages it's in a name, where each letter is a column.
int& FurnaceGUI::arcCursorColumn() {
  switch (arcPage) {
    case ARC_PAGE_SONG: return cursor.xCoarse;
    case ARC_PAGE_PHRASE: return cursor.xFine;
    case ARC_PAGE_MACRO: return arcMacroColumn;
    default: return arcLetter;
  }
}

// The same for its row.
int& FurnaceGUI::arcCursorRow() {
  switch (arcPage) {
    case ARC_PAGE_SONG: return arcSongRow;
    case ARC_PAGE_PHRASE: return cursor.y;
    case ARC_PAGE_MACRO: return arcMacroRow;
    default: return arcBlockRow; // a name is only one row: always the one that's marked
  }
}

// A + B on SONG, PHRASE, MACRO or a name: the D-pad stretches the block from here.
void FurnaceGUI::arcStartBlock() {
  if (arcPastEffects) return; // nothing there to mark
  int grows=2; // the whole column, then everything
  switch (arcPage) {
    case ARC_PAGE_SONG:
      if (arcSongRow>=e->curSubSong->ordersLen) return; // nothing there yet
      break;
    case ARC_PAGE_PHRASE:
    case ARC_PAGE_MACRO:
      break;
    default: {
      const String* name=arcEditedText();
      if (name==NULL || name->empty()) return;
      arcLetter=arcClamp(arcLetter,(int)name->size()-1); // not on the empty spot behind it
      grows=1; // the whole name
      break;
    }
  }
  arcClearMessage();
  arcBlock=true;
  arcBlockGrows=grows;
  arcBlockColumn=arcCursorColumn();
  arcBlockRow=arcCursorRow();
}

// A still held, B again, as in LSDJ: all rows of this column, and once more for all
// columns. The cursor goes to the top, so left and right add columns, and what's copied
// can go right back in at the top of another pattern.
void FurnaceGUI::arcGrowBlock() {
  const bool everyColumn=(arcBlockGrows==1);
  const ArcRect area=arcWholeArea(everyColumn);
  if (area.bottom<area.top) {
    arcSay("NO STEPS HERE");
    return;
  }
  arcBlockGrows--;
  arcBlockColumn=area.right;
  arcBlockRow=area.bottom;
  arcCursorColumn()=area.left;
  arcCursorRow()=area.top;
  arcSelectCursor();
}

// From the first to the last row, of the cursor's column or of all.
ArcRect FurnaceGUI::arcWholeArea(bool everyColumn) {
  if (arcPage==ARC_PAGE_MACRO) return arcMacroArea(everyColumn);
  const String* name=arcEditedText();
  if (name!=NULL) return {0,arcBlockRow,(int)name->size()-1,arcBlockRow};

  const DivSubSong* sub=e->curSubSong;
  const bool isSong=(arcPage==ARC_PAGE_SONG);
  const int lastRow=(isSong?sub->ordersLen:sub->patLen)-1;
  // in a phrase: note, instrument and volume, then two for each effect
  const int lastColumn=isSong?(e->getTotalChannelCount()-1):(2+e->curPat[cursor.xCoarse].effectCols*2);
  if (everyColumn) return {0,0,lastColumn,lastRow};
  return {arcCursorColumn(),0,arcCursorColumn(),lastRow};
}

// The bottom line while something is being marked.
String FurnaceGUI::arcBlockHint() {
  const bool isSong=(arcPage==ARC_PAGE_SONG);
  // A still down from starting it
  if (gamepadHeld[ARC_A] && arcBlockGrows>0) {
    return (arcBlockGrows==2)?"TAP B AGAIN: ALL ROWS":"TAP B AGAIN: EVERYTHING";
  }
  if (arcEditedText()!=NULL) return "LEFT/RIGHT: MARK  A: DELETE  C: CANCEL";
  // B down: what the D-pad changes
  if (arcBlockHeld) {
    const ArcRect marked=arcMarked();
    const bool onlyFirst=(!isSong && marked.right>marked.left);
    return onlyFirst?"D-PAD: CHANGE THE FIRST COLUMN":"D-PAD: CHANGE ALL OF THEM";
  }
  if (isSong && gamepadHeld[ARC_A]) return "TAP START: TAKE THEM OUT";
  if (isSong) return "B: COPY, HOLD: CHANGE  C: BACK   HOLD A, TAP START: TAKE OUT   D-PAD: MARK MORE";
  return "B: COPY, HOLD: CHANGE  A: CUT  C: BACK   D-PAD: MARK MORE";
}

// The marked block, or just the cursor.
ArcRect FurnaceGUI::arcMarked() {
  const int column=arcCursorColumn(), row=arcCursorRow();
  ArcRect marked={column,row,column,row};
  if (arcBlock) {
    marked.left=MIN(column,arcBlockColumn);
    marked.right=MAX(column,arcBlockColumn);
    marked.top=MIN(row,arcBlockRow);
    marked.bottom=MAX(row,arcBlockRow);
  }
  return marked;
}

// For drawing: whether this spot is marked.
bool FurnaceGUI::arcInBlock(int column, int row) {
  if (!arcBlock) return false;
  const ArcRect marked=arcMarked();
  return column>=marked.left && column<=marked.right && row>=marked.top && row<=marked.bottom;
}

// B held in a block, D-pad: what's marked goes up or down together (Joey, 2026-12-29).
// If one of them can't go that far, they all stay: the distances between them matter.
void FurnaceGUI::arcChangeBlock(int small, int big) {
  arcBlockCopies=false; // letting go of B doesn't copy anymore
  arcClearMessage();
  const ArcRect marked=arcMarked();
  switch (arcPage) {
    case ARC_PAGE_SONG: arcChangeOrders(marked,small+big*16); break;
    case ARC_PAGE_PHRASE: arcTransposeBlock(marked,small,big); break;
    case ARC_PAGE_MACRO: arcChangeMacroBlock(marked,small,big); break;
    default: break;
  }
}

// SONG: every marked pattern number.
void FurnaceGUI::arcChangeOrders(const ArcRect& marked, int amount) {
  // look first
  for (int chan=marked.left; chan<=marked.right; chan++) {
    for (int row=marked.top; row<=marked.bottom; row++) {
      const int changed=e->curOrders->ord[chan][row]+amount;
      if (changed<0 || changed>=DIV_MAX_PATTERNS) {
        arcSay(arcTooFar);
        return;
      }
    }
  }
  // then change
  prepareUndo(GUI_UNDO_CHANGE_ORDER);
  e->lockSave([this,marked,amount]() {
    for (int chan=marked.left; chan<=marked.right; chan++) {
      for (int row=marked.top; row<=marked.bottom; row++) e->curOrders->ord[chan][row]+=amount;
    }
  });
  makeUndo(GUI_UNDO_CHANGE_ORDER);
  recalcTimestamps=true;
}

// PHRASE: only the first marked column. With a whole phrase marked, that's its notes: the
// instruments and volumes shouldn't move along with them.
void FurnaceGUI::arcTransposeBlock(const ArcRect& marked, int small, int big) {
  const int chan=cursor.xCoarse, column=marked.left;
  const bool isNote=(column==DIV_PAT_NOTE);
  const int amount=small+big*(isNote?12:16);
  int highest=255;
  if (isNote) highest=arcNoteCount-1;
  if (column==DIV_PAT_INS) highest=(int)e->song.ins.size()-1;
  if (column==DIV_PAT_VOL) highest=e->getMaxVolumeChan(chan);

  // look first. OFF and the like aren't notes: Furnace leaves them alone
  bool found=false;
  const DivPattern* pat=e->curPat[chan].getPattern(e->curOrders->ord[chan][curOrder],true);
  for (int row=marked.top; row<=marked.bottom; row++) {
    const int value=pat->newData[row][column];
    if (value<0 || (isNote && value>=arcNoteCount)) continue;
    found=true;
    if (value+amount<0 || value+amount>highest) {
      arcSay(arcTooFar);
      return;
    }
  }
  if (!found) {
    arcSay(arcNothingToChange);
    return;
  }
  // then change, with Furnace's own transpose and its undo
  selStart=SelectionPoint(chan,column,marked.top,curOrder);
  selEnd=SelectionPoint(chan,column,marked.bottom,curOrder);
  OperationMask everything;
  doTranspose(amount,everything);
  arcSelectCursor();
}

// SONG and MACRO have a clipboard of their own; PHRASE uses Furnace's.
void FurnaceGUI::arcCopy(bool cut) {
  if (arcPastEffects) return;
  const ArcRect marked=arcMarked();
  arcTapAt=0;
  if (arcPage==ARC_PAGE_SONG) {
    // the empty row past the end has nothing to copy
    if (marked.bottom<e->curSubSong->ordersLen) {
      arcSongClip.clear();
      for (int row=marked.top; row<=marked.bottom; row++) {
        std::vector<unsigned char> line;
        for (int chan=marked.left; chan<=marked.right; chan++) {
          line.push_back(e->curOrders->ord[chan][row]);
        }
        arcSongClip.push_back(line);
      }
      arcSay("COPIED");
    }
  } else if (arcPage==ARC_PAGE_PHRASE) {
    // mark the same part the way Furnace does, and let it copy
    const int chan=cursor.xCoarse;
    selStart=SelectionPoint(chan,marked.left,marked.top,curOrder);
    selEnd=SelectionPoint(chan,marked.right,marked.bottom,curOrder);
    doCopy(cut,true,selStart,selEnd);
    arcSelectCursor();
    arcSay(cut?"CUT":"COPIED");
  } else if (arcPage==ARC_PAGE_MACRO) {
    arcCopyMacro(cut);
  }
  arcBlock=false;
}

// C twice
void FurnaceGUI::arcPaste() {
  if (arcPastEffects) return;
  if (arcPage==ARC_PAGE_SONG) {
    if (arcSongClip.empty()) return;
    if (arcSongRow>=e->curSubSong->ordersLen) {
      arcSay("NO ROW HERE YET. B: ADD ONE");
      return;
    }
    // from the cursor right and down; what would end up outside the song is left out
    prepareUndo(GUI_UNDO_CHANGE_ORDER);
    e->lockSave([this]() {
      for (size_t i=0; i<arcSongClip.size(); i++) {
        for (size_t j=0; j<arcSongClip[i].size(); j++) {
          const int row=arcSongRow+i, chan=cursor.xCoarse+j;
          if (row>=e->curSubSong->ordersLen || chan>=e->getTotalChannelCount()) continue;
          e->curOrders->ord[chan][row]=arcSongClip[i][j];
        }
      }
    });
    makeUndo(GUI_UNDO_CHANGE_ORDER);
    recalcTimestamps=true;
    arcSay("PASTED");
  } else if (arcPage==ARC_PAGE_PHRASE) {
    const SelectionPoint here=cursor;
    arcSelectCursor();
    doPaste();
    cursor=here; // Furnace moves it past what was pasted
    arcSelectCursor();
    arcSay("PASTED");
  } else if (arcPage==ARC_PAGE_MACRO) {
    arcPasteMacro();
  }
}

// SONG, A held, Start: deletes the row (Joey, 2027-01-01). With a block marked, only that
// goes, and what's below it moves up in those channels only. An order always has a pattern,
// so empty ones fill the end there. With every channel marked, whole rows go.
void FurnaceGUI::arcTakeOutOfSong() {
  arcTapAt=0;
  if (e->isPlaying()) {
    arcSay("STOP FIRST");
    return;
  }
  // what goes: the row in every channel, or what's marked
  const int channels=e->getTotalChannelCount();
  ArcRect marked=arcMarked();
  if (!arcBlock) {
    marked.left=0;
    marked.right=channels-1;
  }
  const int length=e->curSubSong->ordersLen;
  const int removed=marked.bottom-marked.top+1;
  const bool wholeRows=(marked.left==0 && marked.right==channels-1);
  if (marked.bottom>=length) return;
  if (wholeRows && removed>=length) {
    arcSay("A SONG NEEDS AT LEAST ONE ROW");
    return;
  }
  // find the patterns for the end first: if there are not enough, nothing changes
  std::vector<int> empty(channels,0);
  if (!wholeRows && !arcFindEmptyPatterns(marked.left,marked.right,empty)) return;

  // move up what is below
  prepareUndo(GUI_UNDO_CHANGE_ORDER);
  e->lockSave([&]() {
    for (int chan=marked.left; chan<=marked.right; chan++) {
      unsigned char* numbers=e->curOrders->ord[chan];
      for (int row=marked.top; row<length; row++) {
        numbers[row]=(row+removed<length)?numbers[row+removed]:empty[chan];
      }
    }
    if (wholeRows) e->curSubSong->ordersLen-=removed;
  });
  // the place that was going to play may be gone
  e->setOrder(MIN(e->getOrder(),e->curSubSong->ordersLen-1));
  makeUndo(GUI_UNDO_CHANGE_ORDER);
  recalcTimestamps=true;
  arcBlock=false;
  arcSay(wholeRows?"ROW DELETED   L2: UNDO":"TAKEN OUT   L2: UNDO");
}

// SONG, C held, Start: puts what was copied here and moves the rest of those
// channels down. The song gets longer, so the other channels get empty patterns
// at the end.
void FurnaceGUI::arcInsertInSong() {
  arcTapAt=0;
  if (e->isPlaying()) {
    arcSay("STOP FIRST");
    return;
  }
  if (arcSongClip.empty()) {
    arcSay("COPY FIRST: HOLD B, TAP A");
    return;
  }
  // where it goes, and whether there is room
  const int channels=e->getTotalChannelCount();
  const int added=arcSongClip.size();
  const int left=cursor.xCoarse, right=left+(int)arcSongClip[0].size()-1;
  const int top=arcSongRow;
  const int oldLength=e->curSubSong->ordersLen, length=oldLength+added;
  if (right>=channels || length>=DIV_MAX_PATTERNS) {
    arcSay("NO ROOM");
    return;
  }
  // the other channels need patterns for the end: if there are not enough, nothing
  // changes
  std::vector<int> empty(channels,0);
  if (!arcFindEmptyPatterns(0,left-1,empty)) return;
  if (!arcFindEmptyPatterns(right+1,channels-1,empty)) return;

  prepareUndo(GUI_UNDO_CHANGE_ORDER);
  e->lockSave([&]() {
    for (int chan=0; chan<channels; chan++) {
      unsigned char* numbers=e->curOrders->ord[chan];
      // a channel beside it: only longer
      if (chan<left || chan>right) {
        for (int row=oldLength; row<length; row++) numbers[row]=empty[chan];
        continue;
      }
      // move down what is below, from the end up so nothing is overwritten, then fill
      // the gap
      for (int row=length-1; row>=top+added; row--) numbers[row]=numbers[row-added];
      for (int i=0; i<added; i++) numbers[top+i]=arcSongClip[i][chan-left];
    }
    e->curSubSong->ordersLen=length;
  });
  makeUndo(GUI_UNDO_CHANGE_ORDER);
  recalcTimestamps=true;
  arcSay("INSERTED");
}

// --- playing ------------------------------------------------------------------

// Start. On SONG, it plays from the cursor's row.
void FurnaceGUI::arcPlayOrStop() {
  if (arcPage==ARC_PAGE_SONG && !e->isPlaying()) {
    curOrder=arcClamp(arcSongRow,e->curSubSong->ordersLen-1);
  }
  doAction(GUI_ACTION_PLAY_TOGGLE);
}

// C + B. On FILES, where there's nothing to play, it's the menu.
void FurnaceGUI::arcPlayFromCursor() {
  if (arcPage==ARC_PAGE_FILES) {
    arcOpenFilesMenu();
    return;
  }
  if (arcPage==ARC_PAGE_SONG) {
    curOrder=arcClamp(arcSongRow,e->curSubSong->ordersLen-1);
    play();
  } else {
    play(arcPage==ARC_PAGE_PHRASE?cursor.y:0);
  }
}

// Plays a note on a channel until B is let go. Silent while the song plays.
void FurnaceGUI::arcPlayNote(int ins, int note, int chan) {
  arcStopNote();
  if (e->isPlaying() || note<0 || note>=arcNoteCount) return;
  e->setMidiBaseChan(chan);
  e->synchronized([this,ins,note]() {
    e->autoNoteOn(-1,ins,note);
  });
  arcNotePlaying=note;
}

// Whether that's the noise channel of the Genesis's PSG.
bool FurnaceGUI::arcIsPSGNoise(int chan) {
  return e->getChannelType(chan)==DIV_CH_NOISE && e->getPreferInsType(chan)==DIV_INS_STD;
}

// INSTR and MACRO: where to listen to the instrument. That's the cursor's channel, except
// that a PSG instrument with noise steps would only be a beep on the others.
int FurnaceGUI::arcListenChannel() {
  const DivInstrument* ins=arcInstrument();
  const bool isNoise=(ins!=NULL && ins->type==DIV_INS_STD && ins->std.dutyMacro.len>0);
  if (!isNoise || arcIsPSGNoise(cursor.xCoarse)) return cursor.xCoarse;
  for (int i=0; i<e->getTotalChannelCount(); i++) {
    if (arcIsPSGNoise(i)) return i;
  }
  return cursor.xCoarse;
}

// INSTR and MACRO: the instrument, the way the song uses it. If PHRASE's cursor is on one of
// its notes, that's the one to hear: noise above all sounds very different at C-4.
void FurnaceGUI::arcPlayInstrument() {
  const short* row=arcRow();
  const int note=row[DIV_PAT_NOTE];
  const bool isItsNote=(row[DIV_PAT_INS]==curIns && note>=0 && note<arcNoteCount);
  arcPlayNote(curIns,isItsNote?note:arcAuditionNote,arcListenChannel());
}

// SAMPLE and WAVE: the raw sound, without an instrument
void FurnaceGUI::arcPlaySample() {
  if (curSample<0 || curSample>=(int)e->song.sample.size()) return;
  // only the part for a tool, if one is picked. Else all of it
  int start=0, end=0;
  const bool isMarked=arcSamplePart(start,end);
  e->previewSample(curSample,-1,start,isMarked?end:-1); // -1: to the end, and its loop
  arcSamplePlaying=true;
}

// The wave at C-4.
void FurnaceGUI::arcPlayWave() {
  if (curWave<0 || curWave>=(int)e->song.wave.size()) return;
  e->previewWave(curWave,arcAuditionNote);
  arcWavePlaying=true;
}

// After every change to a note or its instrument in PHRASE, if LISTEN is on.
void FurnaceGUI::arcPlayCell() {
  const short* row=arcRow();
  if (!arcListen || cursor.xFine>DIV_PAT_INS) return;
  const int ins=row[DIV_PAT_INS]<0?arcFittingInstrument():row[DIV_PAT_INS];
  arcPlayNote(ins,row[DIV_PAT_NOTE],cursor.xCoarse);
}

// B let go: stops whatever it was playing.
void FurnaceGUI::arcStopNote() {
  if (arcSamplePlaying) e->stopSamplePreview();
  if (arcWavePlaying) e->stopWavePreview();
  arcSamplePlaying=false;
  arcWavePlaying=false;
  if (arcNotePlaying<0) return;
  const int note=arcNotePlaying;
  arcNotePlaying=-1;
  e->synchronized([this,note]() {
    e->autoNoteOff(-1,note);
  });
}

// --- editing ------------------------------------------------------------------

// Whether this B came soon after another one. A third one starts over.
bool FurnaceGUI::arcIsDoubleTap() {
  const Uint32 now=SDL_GetTicks();
  const bool isDouble=(arcTapAt!=0 && now-arcTapAt<arcDoubleTapTime);
  arcTapAt=isDouble?0:now;
  return isDouble;
}

// B: insert on an empty spot, pick up (and listen to) a filled one
void FurnaceGUI::arcInsertOrPick() {
  switch (arcPage) {
    case ARC_PAGE_SONG: arcTapSong(); break;
    case ARC_PAGE_PHRASE: arcTapPhrase(); break;
    case ARC_PAGE_MACRO: arcTapMacro(); break;
    case ARC_PAGE_FILES: arcTapFiles(); break;
    case ARC_PAGE_GROOVE: arcTapGroove(); break;
    case ARC_PAGE_HELP: arcTapHelp(); break;
    case ARC_PAGE_SCOPE: break;
    default: arcTapField(); break;
  }
}

// B + D-pad
void FurnaceGUI::arcChange(int small, int big) {
  arcTapAt=0;
  switch (arcPage) {
    case ARC_PAGE_SONG:
      // up and down change the first of the two digits
      if (arcSongRow<e->curSubSong->ordersLen) {
        const int now=e->curOrders->ord[cursor.xCoarse][arcSongRow];
        arcSetOrder(arcClamp(now+small+big*16,DIV_MAX_PATTERNS-1));
      }
      break;
    case ARC_PAGE_PHRASE: arcChangePhrase(small,big); break;
    case ARC_PAGE_MACRO: arcChangeMacro(small,big); break;
    case ARC_PAGE_FILES: arcChangeFileName(small,big); break;
    case ARC_PAGE_GROOVE: arcChangeGroove(small,big); break;
    case ARC_PAGE_WAVE: arcChangeWave(small,big); break;
    case ARC_PAGE_HELP: break;
    case ARC_PAGE_SCOPE: break;
    default: arcChangeField(small,big); break;
  }
}

// B + D-pad in PHRASE. Furnace's own transpose does the work, and its undo.
void FurnaceGUI::arcChangePhrase(int small, int big) {
  if (arcPastEffects) return;
  const bool isNote=(cursor.xFine==DIV_PAT_NOTE);
  const int now=arcRow()[cursor.xFine];
  int amount=small+big*(isNote?12:16);
  // an octave past the end would land on a different note: stay put instead
  if (isNote && (now+amount<0 || now+amount>=arcNoteCount)) return;
  if (now>=0 && DIV_PAT_IS_EFFECT(cursor.xFine)) {
    amount=arcNextEffect(now,amount)-now; // most numbers do nothing
    if (amount==0) return;
  } else if (now>=0 && cursor.xFine==DIV_PAT_INS && !e->song.ins.empty()) {
    amount=arcNextInstrument(now,amount)-now;
    if (amount==0) {
      arcSay("NO MORE THAT FIT THIS CHANNEL");
      return;
    }
  }
  arcSelectCursor();
  OperationMask everything;
  doTranspose(amount,everything);
  arcRemember();
  arcPlayCell();
}

// B held, C: the next B puts it back. C again on the now empty note: OFF, which
// silences the channel from there.
void FurnaceGUI::arcCut() {
  arcTapAt=0;
  arcStopNote();
  if (arcEditedText()!=NULL) {
    arcDeleteText();
    return;
  }
  switch (arcPage) {
    // screens with a way of their own
    case ARC_PAGE_SONG: arcEmptyPattern(); return;
    case ARC_PAGE_MACRO: arcCutMacro(); return;
    case ARC_PAGE_GROOVE: arcCutGroove(); return;
    case ARC_PAGE_WAVE: arcStampWave(); return;
    case ARC_PAGE_PHRASE: break;
    default: return;
  }
  // PHRASE: what is under the cursor
  if (arcPastEffects) {
    arcRemoveEffect();
    return;
  }
  arcSelectCursor();
  if (cursor.xFine==DIV_PAT_NOTE && arcRow()[DIV_PAT_NOTE]<0) {
    arcWriteCell(DIV_NOTE_OFF);
    return;
  }
  arcRemember();
  doDelete();
}

// Puts a pattern number under SONG's cursor.
void FurnaceGUI::arcSetOrder(int pattern) {
  const int chan=cursor.xCoarse, row=arcSongRow;
  prepareUndo(GUI_UNDO_CHANGE_ORDER);
  e->lockSave([this,chan,row,pattern]() {
    e->curOrders->ord[chan][row]=pattern;
  });
  makeUndo(GUI_UNDO_CHANGE_ORDER);
  recalcTimestamps=true;
}

// An empty pattern this channel doesn't use yet. If there is none, says so and
// returns -1.
int FurnaceGUI::arcUnusedPattern(int chan) {
  for (int i=0; i<DIV_MAX_PATTERNS; i++) {
    bool used=false;
    for (int j=0; j<e->curSubSong->ordersLen && !used; j++) {
      used=(e->curOrders->ord[chan][j]==i);
    }
    // a leftover pattern may still have notes in it: leave it alone
    if (!used && (e->curPat[chan].data[i]==NULL || e->curPat[chan].data[i]->isEmpty())) return i;
  }
  arcSay("NO UNUSED PATTERNS LEFT");
  return -1;
}

// One for each of these channels, or false if one of them has none left.
bool FurnaceGUI::arcFindEmptyPatterns(int firstChan, int lastChan, std::vector<int>& empty) {
  for (int chan=firstChan; chan<=lastChan; chan++) {
    empty[chan]=arcUnusedPattern(chan);
    if (empty[chan]<0) return false;
  }
  return true;
}

// B held, C on SONG: an order always has a pattern, so cutting it out leaves the
// next unused one there, which is empty.
void FurnaceGUI::arcEmptyPattern() {
  if (arcSongRow>=e->curSubSong->ordersLen) return;
  const int unused=arcUnusedPattern(cursor.xCoarse);
  if (unused<0) return;
  arcSetOrder(unused);
  arcSay("EMPTY PATTERN "+arcHexOr(unused,""));
}

// B past the end: a new row that repeats the last one. B again: a new, empty
// pattern in this channel. B twice on a pattern: a copy to change.
void FurnaceGUI::arcTapSong() {
  const bool doubleTap=arcIsDoubleTap();

  // past the end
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

  // twice: a pattern of its own for this place. After a new row it stays empty, else
  // it starts as a copy
  const int copy=arcUnusedPattern(cursor.xCoarse);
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
  arcSay((arcTapMadeRow?"EMPTY PATTERN ":"CLONED TO PATTERN ")+arcHexOr(copy,""));
}

// The row of the pattern under PHRASE's cursor. DIV_PAT_... are its columns.
short* FurnaceGUI::arcRow() {
  const int chan=cursor.xCoarse;
  return e->curPat[chan].getPattern(e->curOrders->ord[chan][curOrder],true)->newData[cursor.y];
}

// The instrument B inserts: the current one. If that's for other channels, such as an FM one
// on a PSG channel, the last one above the cursor, or else the first one that fits: otherwise
// it sounds different here than in the song (Joey, 2027-01-01). -1 if there are none at all.
int FurnaceGUI::arcFittingInstrument() {
  const int count=(int)e->song.ins.size();
  if (count==0) return -1;
  const int current=arcClamp(curIns,count-1);
  if (arcInstrumentFits(current)) return current;

  // what this channel was using
  const DivPattern* pat=e->curPat[cursor.xCoarse].getPattern(e->curOrders->ord[cursor.xCoarse][curOrder],false);
  for (int row=cursor.y; row>=0; row--) {
    const int above=pat->newData[row][DIV_PAT_INS];
    if (above>=0 && above<count && arcInstrumentFits(above)) return above;
  }
  // any that fits
  for (int i=0; i<count; i++) {
    if (arcInstrumentFits(i)) return i;
  }
  return current;
}

// The value B inserts: the last one used in this column, or a sensible first one.
int FurnaceGUI::arcInsertValue(int column) {
  if (column==DIV_PAT_INS) return arcFittingInstrument();

  if (column==DIV_PAT_VOL) {
    const int maxVol=e->getMaxVolumeChan(cursor.xCoarse);
    return arcLastVolume<0?maxVol:MIN(maxVol,arcLastVolume);
  }
  // it may come from another chip's channel; 00 works on all of them
  if (DIV_PAT_IS_EFFECT(column)) return arcEffectWorks(arcLastEffect)?arcLastEffect:0;
  if (DIV_PAT_IS_EFFECT_VAL(column)) return arcLastEffectValue;
  return arcLastNote;
}

// So that B on an empty spot puts in what was used last.
void FurnaceGUI::arcRemember() {
  const int column=cursor.xFine;
  const int value=arcRow()[column];
  if (value<0) return;

  if (column==DIV_PAT_NOTE) {
    // OFF and the like are not notes
    if (value<arcNoteCount) arcLastNote=value;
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

// A note also gets the current instrument, unless it's OFF.
void FurnaceGUI::arcWriteCell(int value) {
  short* row=arcRow();
  const UndoRegion here(curOrder,cursor.xCoarse,cursor.y,curOrder,cursor.xCoarse,cursor.y);
  prepareUndo(GUI_UNDO_PATTERN_EDIT,here);
  row[cursor.xFine]=value;
  if (cursor.xFine==DIV_PAT_NOTE && value<arcNoteCount) row[DIV_PAT_INS]=arcInsertValue(DIV_PAT_INS);
  makeUndo(GUI_UNDO_PATTERN_EDIT,here);
}

// noteInput() isn't used here: it moves the cursor down after every note.
void FurnaceGUI::arcTapPhrase() {
  if (arcPastEffects) {
    arcEffectDue=true; // when B is let go: with C, it takes one away instead
    return;
  }
  arcSelectCursor();
  const int column=cursor.xFine;
  // only on an instrument: on a note, twice is for listening again
  if (column==DIV_PAT_INS && arcIsDoubleTap()) {
    arcInsertNewInstrument();
    return;
  }
  if (arcRow()[column]<0) {
    arcWriteCell(arcInsertValue(column));
  }
  arcRemember();
  arcPlayCell();
}

// B twice on an instrument in PHRASE: a new one that fits this channel, on its own page
// (Joey, 2026-12-29).
void FurnaceGUI::arcInsertNewInstrument() {
  if (!arcNewInstrument()) return;
  arcWriteCell(curIns);
  arcPage=ARC_PAGE_INSTR;
}

// B on the + in PHRASE: one more effect for every note of this channel, in all its patterns.
// Goes onto the new one.
void FurnaceGUI::arcAddEffect() {
  arcEffectDue=false;
  doAction(GUI_ACTION_PAT_INCREASE_COLUMNS);
  MARK_MODIFIED
  const int effects=e->curPat[cursor.xCoarse].effectCols;
  arcPastEffects=false;
  cursor.xFine=DIV_PAT_FX(effects-1);
  arcSelectCursor();
  arcSay(fmt::sprintf("FX%d ADDED",effects));
}

// Whether there's anything in one of a channel's effect columns, in any pattern.
bool FurnaceGUI::arcEffectIsUsed(int chan, int which) {
  for (const DivPattern* pat: e->curPat[chan].data) {
    if (pat==NULL) continue;
    for (int row=0; row<e->curSubSong->patLen; row++) {
      if (pat->newData[row][DIV_PAT_FX(which)]>=0 || pat->newData[row][DIV_PAT_FXVAL(which)]>=0) return true;
    }
  }
  return false;
}

// B held, C on the +: the last effect column goes. Asks first if that loses something. Until
// the song is saved, B on the + brings it back with everything in it.
void FurnaceGUI::arcRemoveEffect() {
  arcEffectDue=false;
  const int last=e->curPat[cursor.xCoarse].effectCols-1;
  if (last==0) {
    arcSay("THE FIRST ONE STAYS");
    return;
  }
  if (arcEffectIsUsed(cursor.xCoarse,last) && !arcAskTwice("THERE ARE EFFECTS IN IT. C AGAIN: SURE")) return;
  doAction(GUI_ACTION_PAT_DECREASE_COLUMNS);
  MARK_MODIFIED
  cursor.xFine=DIV_PAT_FXVAL(last-1);
  arcSelectCursor();
  arcSay(fmt::sprintf("FX%d REMOVED",last+1));
}
