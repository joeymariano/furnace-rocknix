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
//   OPTIONS   colors, key repeat... kept between songs; the automatic backup's bar
//   SCOPE     what every channel sounds like right now

#include "arcTracker.h"
#include "guiConst.h"

// Where GROOVE and HELP explain things, below their lists.
static const int explanationTop=22; // in characters

// The darker part at the bottom of the page.
static void drawExplanationPanel(const ArcCanvas& c) {
  const int top=explanationTop*cell-4;
  c.box(0,top,sideStripX*cell,pageBottom+4-top,arcColors.panel);
}

// --- GROOVE -----------------------------------------------------------------------

static const int grooveX=4, grooveWidth=6, groovesShown=5; // in characters
static const int grooveRows=16; // the most a groove can have
static const size_t mostGrooves=256; // effect 09 can't count further

// Column 0 is the song's own speed, which is a groove too.
DivGroovePattern* FurnaceGUI::arcGroove(int column) {
  if (column==0) return &e->curSubSong->speeds;
  if (column<0 || column>(int)e->song.grooves.size()) return NULL;
  return &e->song.grooves[column-1];
}

// Every change to a groove goes through here: the song may be playing it right now.
void FurnaceGUI::arcEditGroove(const std::function<void()>& edit) {
  e->lockEngine(edit);
  recalcTimestamps=true;
  MARK_MODIFIED
}

// A column per groove, with the song's own speed first and room for a new one last.
void FurnaceGUI::drawArcGroove(const ArcCanvas& c) {
  const int newColumn=(int)e->song.grooves.size()+1;
  arcGrooveColumn=arcClamp(arcGrooveColumn,newColumn);
  // more than fit: they scroll with the cursor
  const int firstColumn=MAX(0,arcGrooveColumn-(groovesShown-1));
  // the song's own speed has no number, so the first groove, 00, is in column 1
  const auto columnName=[&](int column) {
    if (column==newColumn) return String("NEW");
    return arcHexOr(column-1,"");
  };
  if (arcGrooveColumn==0) {
    drawArcTitle(c,"GROOVE","","THE SONG'S SPEED");
  } else {
    drawArcTitle(c,"GROOVE",columnName(arcGrooveColumn),"TICKS IN EACH ROW");
  }

  for (int row=0; row<grooveRows; row++) arcDrawRowNumber(c,row,row,4);
  for (int i=0; i<groovesShown && firstColumn+i<=newColumn; i++) {
    const int column=firstColumn+i, x=(grooveX+i*grooveWidth)*cell;
    const DivGroovePattern* groove=arcGroove(column); // NULL: room for a new one
    const String label=(column==0)?"SONG":columnName(column);
    c.text(x,2*cell,label.c_str(),column==0?arcColors.yellow:arcColors.cyan);
    if (i%2==0) c.box(x-3,listTop*cell-4,grooveWidth*cell-2,grooveRows*cell+4,arcColors.shade);
    for (int row=0; row<grooveRows; row++) {
      const bool filled=(groove!=NULL && row<groove->len);
      c.value(x,(listTop+row)*cell,filled?fmt::sprintf("%d",groove->val[row]).c_str():"--",
        filled?arcColors.text:arcColors.dim,column==arcGrooveColumn && row==arcGrooveRow);
    }
  }

  // what it means, and what B does here
  const DivGroovePattern* groove=arcGroove(arcGrooveColumn);
  drawExplanationPanel(c);
  c.text(cell,23*cell,"MORE TICKS: A LONGER ROW.",arcColors.dim);
  c.text(cell,24*cell,"8 AND 4 SWING, 6 AND 6 DON'T.",arcColors.dim);
  if (arcGrooveColumn>0 && groove!=NULL) {
    c.text(cell,26*cell,fmt::sprintf("IN A PHRASE: EFFECT 09 %.2X",arcGrooveColumn-1).c_str(),arcColors.text);
  }
  if (groove==NULL) {
    arcSetHint("B: NEW GROOVE");
  } else if (arcGrooveRow>=groove->len) {
    arcSetHint("B: ADD ROWS");
  } else {
    arcSetHint(arcGrooveHint());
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

// One column past the last groove is a new one.
void FurnaceGUI::arcMoveGroove(int x, int y) {
  arcGrooveColumn=arcClamp(arcGrooveColumn+x,(int)e->song.grooves.size()+1);
  arcGrooveRow=arcClamp(arcGrooveRow+y,grooveRows-1);
}

// B: a new groove, more rows, or (twice) the song's speed follows this groove
void FurnaceGUI::arcTapGroove() {
  const bool doubleTap=arcIsDoubleTap();
  DivGroovePattern* groove=arcGroove(arcGrooveColumn);
  const int row=arcGrooveRow;

  if (groove==NULL) {
    if (e->song.grooves.size()>=mostGrooves) {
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
      // the new rows repeat the last one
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

// B + D-pad on a row. Up and down go by 4 ticks.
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
static const int buttonRows=25; // the list of buttons has the whole page

// What the buttons do, for the other half of the page: all of them (Joey, 2027-01-01: "no
// secret presses"). Whoever adds one puts it here, in the page's own "buttons"
// (arcPageSpec) and in README.md. A line without a second half is a heading.
static const char* const buttonHelp[][2]={
  {"HOLD B, C: KEEP B DOWN, TAP C",""},
  {"B, B: TAP IT TWICE",""},
  {"EVERY PAGE",""},
  {"D-PAD","MOVE"},
  {"B","PUT IN, LISTEN"},
  {"HOLD B + D-PAD","CHANGE IT"},
  {"HOLD C + D-PAD","OTHER PAGES"},
  {"START","PLAY, STOP"},
  {"HOLD C, B","PLAY FROM HERE"},
  {"X  Y  Z","MUTE, SOLO, ALL ON"},
  {"L2  R2","UNDO, REDO"},
  {"F (BY VOLUME)","CLOSE FURNACE"},
  {"L1+SEL+START","FORCE IT CLOSED"},
  {"SONG, PHRASE, MACRO",""},
  {"HOLD B, A","COPY"},
  {"C, C","PASTE"},
  {"HOLD A, B","MARK A BLOCK"},
  {"HOLD A, B, B","MARK ALL ROWS"},
  {"ONE MORE B","MARK EVERYTHING"},
  {"IN A BLOCK",""},
  {"D-PAD","MARK MORE"},
  {"B","COPY"},
  {"HOLD B + D-PAD","CHANGE THEM ALL"},
  {"A","CUT (NOT ON SONG)"},
  {"C","CANCEL"},
  {"SONG",""},
  {"B, B","CLONE THE PATTERN"},
  {"HOLD B, C","NEW EMPTY PATTERN"},
  {"HOLD A, START","DELETE THE ROW"},
  {"","OR WHAT'S MARKED"},
  {"HOLD C, START","INSERT THE COPY"},
  {"B PAST THE END","A LONGER SONG"},
  {"HOLD A + D-PAD","CHANNEL, 16 ROWS"},
  {"PHRASE",""},
  {"HOLD B, C","CUT"},
  {"HOLD B, C, C","NOTE OFF"},
  {"B, B ON IN","NEW INSTRUMENT"},
  {"B ON +FX","ADD AN FX COLUMN"},
  {"HOLD B, C ON +","REMOVE THE LAST"},
  {"HOLD A + D-PAD","CHANNEL, PATTERN"},
  {"INSTR",""},
  {"B","LISTEN"},
  {"HOLD A + D-PAD","OTHER INSTRUMENT"},
  {"MACRO",""},
  {"B","ADD STEPS, LISTEN"},
  {"B, B","LOOP FROM HERE"},
  {"HOLD B, C","END BEFORE THIS"},
  {"A + LEFT/RIGHT","OTHER INSTRUMENT"},
  {"A + UP/DOWN","16 ROWS"},
  {"NAMES",""},
  {"B + LEFT/RIGHT","ANOTHER LETTER"},
  {"B + UP/DOWN","CHANGE IT"},
  {"HOLD B, C","DELETE IT"},
  {"HOLD A, B","MARK LETTERS"},
  {"HOLD A, B, B","MARK ALL OF THEM"},
  {"A WHEN MARKED","DELETE THEM"},
  {"C WHEN MARKED","CANCEL"},
  {"SAMPLE",""},
  {"B ON A TOOL","SET ITS START"},
  {"LEFT/RIGHT","MOVE IT"},
  {"A + LEFT/RIGHT","MOVE IT FASTER"},
  {"B","SET THE END, DO IT"},
  {"START","HEAR THAT PART"},
  {"C","BACK OUT"},
  {"HOLD A + D-PAD","OTHER SAMPLE"},
  {"WAVE",""},
  {"HOLD B + D-PAD","DRAW"},
  {"HOLD B, C","READY-MADE SHAPES"},
  {"HOLD A + D-PAD","OTHER WAVE"},
  {"GROOVE",""},
  {"B","NEW, OR MORE ROWS"},
  {"B, B","USE THIS GROOVE"},
  {"HOLD B, C","END HERE, REMOVE"},
  {"FILES",""},
  {"B","OPEN A FOLDER"},
  {"HOLD C, B","MENU, OR GO BACK"},
  {"","OR A NAME IS DONE"},
  {"A + UP/DOWN","16 ROWS"},
  {"SCOPE",""},
  {"D-PAD","CHOOSE A CHANNEL"},
  {"HELP",""},
  {"A + LEFT/RIGHT","EFFECTS, BUTTONS"},
  {"A + UP/DOWN","16 ROWS"},
  {"B ON AN EFFECT","PUT IT IN A PHRASE"},
  {"MENUS",""},
  {"UP/DOWN","MOVE"},
  {"B","CHOOSE"},
  {"A","GO BACK"},
  {"OPTIONS > OTHER",""},
  {"UP/DOWN","ONE LINE"},
  {"LEFT/RIGHT","HALF A PAGE"},
  {"A","GO BACK"}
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

// Whether this channel is made for that instrument, by Furnace's own rule.
bool FurnaceGUI::arcInstrumentFits(int which) {
  const DivInstrumentType first=e->getPreferInsType(cursor.xCoarse), second=e->getPreferInsSecondType(cursor.xCoarse);
  const DivInstrumentType type=e->song.ins[which]->type;
  return first==DIV_INS_NULL || type==first || type==second;
}

// That far on, or the next one after it that works. At the end, the last one that
// works. From 0 to last.
static int nextThatWorks(int from, int amount, int last, const std::function<bool(int)>& works) {
  const int step=(amount<0)?-1:1;
  const int target=arcClamp(from+amount,last);
  for (int i=target; i>=0 && i<=last; i+=step) {
    if (i!=from && works(i)) return i;
  }
  for (int i=target; i!=from && i>=0 && i<=last; i-=step) {
    if (works(i)) return i;
  }
  return from;
}

// B + D-pad on an effect or an instrument in PHRASE: skips what does nothing on this
// channel.
int FurnaceGUI::arcNextEffect(int from, int amount) {
  return nextThatWorks(from,amount,255,[this](int i) {
    return arcEffectWorks(i);
  });
}

// The same for instruments, such as FM ones on a PSG channel.
int FurnaceGUI::arcNextInstrument(int from, int amount) {
  return nextThatWorks(from,amount,(int)e->song.ins.size()-1,[this](int i) {
    return arcInstrumentFits(i);
  });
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

  // the cursor is on an effect in the phrase: go to it, or to the range it is in
  const int column=cursor.xFine;
  arcHelpRow=arcClamp(arcHelpRow,(int)arcHelpEffects.size()-1);
  if (column<=DIV_PAT_VOL) return;
  const int effect=arcRow()[DIV_PAT_IS_EFFECT(column)?column:(column-1)];
  for (size_t i=0; i<arcHelpEffects.size(); i++) {
    if (effect>=0 && arcHelpEffects[i]<=effect) arcHelpRow=i;
  }
}

// Two halves: the buttons, or this channel's effects with the whole text below.
void FurnaceGUI::drawArcHelp(const ArcCanvas& c) {
  if (arcHelpButtons) {
    drawArcTitle(c,"HELP","","BUTTONS");
    for (int line=0; line<buttonRows; line++) {
      const char* const* entry=buttonHelp[arcHelpTop+line];
      const bool isHeading=(entry[1][0]==0);
      c.text(cell,(3+line)*cell,entry[0],isHeading?arcColors.yellow:arcColors.cyan);
      c.text(16*cell,(3+line)*cell,entry[1],arcColors.text);
    }
    arcSetHint("UP/DOWN: MORE  HOLD A + LEFT: EFFECTS");
    return;
  }

  drawArcTitle(c,"HELP","",String("EFFECTS ON ")+e->getChannelShortName(cursor.xCoarse));
  // the list: number and name
  const int count=(int)arcHelpEffects.size();
  const int firstRow=arcFirstRowShown(arcHelpRow,count,helpRows);
  for (int line=0; line<helpRows && firstRow+line<count; line++) {
    const int effect=arcHelpEffects[firstRow+line];
    const String text=arcUpperCase(e->getEffectDesc(effect,cursor.xCoarse)); // "04xy: Vibrato (...)"
    const size_t colon=text.find(':');
    const int y=(3+line)*cell-4; // in the middle between the title and the panel
    c.value(cell,y,text.substr(0,colon).c_str(),arcColors.pink,firstRow+line==arcHelpRow);
    if (colon!=String::npos) c.text(6*cell,y,text.substr(MIN(text.size(),colon+2),sideStripX-7).c_str(),arcColors.text);
  }

  // everything Furnace says about the one under the cursor
  if (arcHelpRow<count) {
    drawExplanationPanel(c);
    int y=explanationTop*cell;
    const String description=arcUpperCase(e->getEffectDesc(arcHelpEffects[arcHelpRow],cursor.xCoarse));
    for (const String& line: arcWrapText(description,pageWidth)) {
      c.text(pageX*cell,y,line.c_str(),arcColors.yellow);
      y+=cell;
    }
  }
  arcSetHint("B: USE IT  HOLD A + RIGHT: BUTTONS");
}

// Up and down in the list of effects, or through the buttons.
void FurnaceGUI::arcMoveHelp(int y) {
  if (arcHelpButtons) {
    arcHelpTop=arcClamp(arcHelpTop+y,buttonHelpCount-buttonRows);
    return;
  }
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

// One line per option; none of them are part of the song.
std::vector<ArcField> FurnaceGUI::arcOptionFields() {
  std::vector<ArcField> fields;
  int y=4; // in characters, moved down by every option
  const auto addOption=[&](const char* label, const String& shown,
    const ArcRange& range, const char* hint, const ArcSetter& set) {
    fields.push_back(arcNumberField(label,{1,13,y},shown,range,hint,set));
    fields.back().inSong=false;
    y+=2;
  };
  addOption("COLORS",arcColors.name,{arcPalette,0,arcPaletteCount()-1,1},"HOLD B: CHOOSE",[this](int value) {
    arcPalette=value;
  });
  // both in frames, 60 a second
  addOption("KEY DELAY",fmt::sprintf("%d",arcKeyDelay),{arcKeyDelay,4,60,1},"WAIT BEFORE THE D-PAD REPEATS",[this](int value) {
    arcKeyDelay=value;
  });
  addOption("KEY REPEAT",fmt::sprintf("%d",arcKeyRepeat),{arcKeyRepeat,1,30,1},
    "TIME BETWEEN REPEATS: 1 IS FASTEST",[this](int value) {
    arcKeyRepeat=value;
  });
  addOption("LISTEN",arcListen?"ON":"OFF",{arcListen,0,1,1},"HEAR NOTES WHILE PUTTING THEM IN",[this](int value) {
    arcListen=value;
  });
  const bool isLight=(settings.ym2612Core==1);
  const char* chipHint=isLight?"YMFM: LIGHT, LESS EXACT. WAVS: NUKED":"NUKED: EXACT, LIKE THE CHIP, BUT HEAVY";
  addOption("FM CHIP",isLight?"YMFM":"NUKED",{isLight,0,1,1},chipHint,[this](int value) {
    arcSetFMChip(value);
  });
  addOption("SOUND LOG",arcWatchOn?"ON":"OFF",{arcWatchOn,0,1,1},"NOTES DOWN WHEN THE SOUND FALLS BEHIND",[this](int value) {
    arcSetWatch(value);
  });
  // where the sound goes: only on ROCKNIX, where a script can find out
  if (!arcSoundOutput.outputs.empty()) {
    fields.push_back(arcSoundField("OUTPUT",y,arcSoundOutput.outputs,"use","HOLD B: SPEAKER, OR PAIRED EARBUDS"));
    y+=2;
    if (arcSoundOutput.qualities.empty()) {
      fields.push_back(arcSoundField("BT QUALITY",y,{},"quality","CONNECT EARBUDS FIRST: OUTPUT"));
    } else {
      fields.push_back(arcSoundField("BT QUALITY",y,arcSoundOutput.qualities,"quality","IF IT DROPS OUT, TRY ANOTHER ONE"));
    }
    y+=2;
  }
  // two buttons at the bottom
  y++;
  fields.push_back(arcButtonField("PANIC",1,y,"B: SILENCE A STUCK NOTE",[this]() {
    doAction(GUI_ACTION_PANIC);
    arcSay("ALL QUIET");
  }));
  fields.push_back(arcButtonField("OTHER",13,y,"B: LEVELS, REGISTERS, STATS...",[this]() {
    arcOtherList=true;
    arcMenuChoice=0;
  }));
  return fields;
}

// The options, or the view of OTHER that's open.
void FurnaceGUI::drawArcOptions(const ArcCanvas& c) {
  arcUpdateSoundOutput();
  if (arcOtherView(arcOther)!=NULL) {
    drawArcOther(c);
    return;
  }
  std::vector<ArcField> fields=arcOptionFields();
  drawArcTitle(c,"OPTIONS","","");
  c.text(cell,23*cell,"FURNACE " DIV_VERSION,arcColors.dim);
  c.text(cell,24*cell,"TILDEARROW AND CONTRIBUTORS",arcColors.dim);
  c.text(cell,25*cell,"LOOK AND FONT FROM GENMDDJ",arcColors.dim);
  drawArcFields(c,fields);
}

// Which copy of the Genesis's FM chip plays: Nuked or ymfm. Exported files use their
// own setting.
void FurnaceGUI::arcSetFMChip(int core) {
  if (settings.ym2612Core==core) return;
  settings.ym2612Core=core;
  e->setConf("ym2612Core",core);
  if (!e->switchMaster(true)) showError(_("could not initialize audio!"));
}

// Right away: the quit shortcut may not leave Furnace the time to do it.
void FurnaceGUI::arcSaveOptions() {
  commitState(e->getConfObject());
  e->saveConf();
}

// --- the automatic backup ---------------------------------------------------------
//
// Furnace makes one every 30 seconds after a change. Some changes have to wait for it,
// and the sound with them, so the buttons do nothing until it's done.

// Whether now is a good moment: not in the middle of something. Busy hands get about
// a minute; then the first moment without a button will do.
bool FurnaceGUI::arcReadyForBackup() {
  static const Uint32 pause=1000; // ms since the last button
  static const int triesBeforeInsisting=600; // ten a second

  bool isHolding=gamepadL2Held || gamepadR2Held;
  for (const bool i: gamepadHeld) isHolding=isHolding || i;
  const bool isPausing=SDL_TICKS_PASSED(SDL_GetTicks(),gamepadPressedAt+pause);
  if (isHolding || (!isPausing && ++arcBackupTries<triesBeforeInsisting)) return false;

  arcBackupTries=0;
  arcBackupProgress=0.2f;
  arcBackupShownUntil=SDL_GetTicks()+600; // long enough to read, however quick it is
  return true;
}

// Whether Furnace is writing one right now, in the background.
bool FurnaceGUI::arcIsBackingUp() {
  return backupTask.valid() && backupTask.wait_for(std::chrono::seconds(0))!=std::future_status::ready;
}

// A progress bar in place of the hint. False if there's nothing to show.
bool FurnaceGUI::drawArcBackup(const ArcCanvas& c) {
  const bool isWorking=arcIsBackingUp();
  if (!isWorking && SDL_TICKS_PASSED(SDL_GetTicks(),arcBackupShownUntil)) return false;
  WAKE_UP; // no power-saving sleep: the bar moves
  const int y=hintY*cell+4, width=gridCols*cell;
  c.box(0,y,width,12,arcColors.dim);
  c.box(0,y,(int)(width*(isWorking?(float)arcBackupProgress:1.0f)),12,arcColors.green);
  c.text(cell,y+2,isWorking?"SAVING A BACKUP...":"BACKUP SAVED",arcColors.back);
  return true;
}

// --- the watcher (arcWatch.cpp) ---------------------------------------------------

// OPTIONS > SOUND LOG. It goes beside furnace.cfg.
void FurnaceGUI::arcSetWatch(bool on) {
  arcWatchOn=on;
  if (on && arcTracker) {
    arcWatch.start(e->getConfigPath()+DIR_SEPARATOR_STR+"watch.csv",&e->soundTiming);
  } else {
    arcWatch.stop();
  }
}

// Once per frame.
void FurnaceGUI::arcTellWatch() {
  if (!arcTracker || !arcWatchOn) return;
  // in the order of ArcPages
  static const char* const pages[ARC_PAGE_COUNT]={
    "PROJECT","GROOVE","HELP","OPTIONS","SONG","PHRASE","INSTR","MACRO","FILES","SCOPE","SAMPLE","WAVE"
  };
  // what is going on, so that the log can tell what made the sound fall behind
  ArcWatchState now;
  now.page=pages[arcPage];
  now.song=arcOpenSongName();
  now.fmChip=(settings.ym2612Core==1)?"YMFM":"NUKED";
  for (int i=0; i<SDL_CONTROLLER_BUTTON_MAX; i++) {
    if (gamepadHeld[i]) now.buttons|=1u<<i;
  }
  now.playing=e->isPlaying();
  now.backup=arcIsBackingUp();
  now.bufferSize=e->getAudioDescGot().bufsize;
  now.frameTime=1000.0f*(layoutTimeDelta+renderTimeDelta+drawTimeDelta)/SDL_GetPerformanceFrequency();
  arcWatch.tell(now);
}

// --- SCOPE ------------------------------------------------------------------------

static const int scopeTop=2*cell, scopeHeight=pageBottom-scopeTop+3; // in dots
static const int scopeColumns=2;
static const int scopePoints=112; // one per dot
static const int scopeSamples=1400; // about 20 ms: one wave of a low bass note

// The latest sound of a channel, starting where the wave crosses its middle so
// it stands still on screen.
static std::vector<float> latestWave(const DivDispatchOscBuffer* sound) {
  // twice as much as fits, to have a choice of where to start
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

  // from the middle back, the last place where it goes up through its own center
  const float middle=(low+high)*0.5f;
  int start=scopeSamples;
  for (int i=scopeSamples; i>0; i--) {
    if (recent[i-1]<middle && recent[i]>=middle) {
      start=i;
      break;
    }
  }
  // fewer points than sounds: enough for the screen
  std::vector<float> wave(scopePoints);
  for (int i=0; i<scopePoints; i++) {
    wave[i]=recent[MIN((int)recent.size()-1,start+i*scopeSamples/scopePoints)]-middle;
  }
  return wave;
}

// Every channel's wave and volume, two in a row.
void FurnaceGUI::drawArcScope(const ArcCanvas& c) {
  const int channels=e->getTotalChannelCount();
  // the more channels, the lower each one
  const int rows=(channels+scopeColumns-1)/scopeColumns;
  const int width=sideStripX*cell/scopeColumns, height=scopeHeight/MAX(1,rows);
  drawArcTitle(c,"SCOPE","",e->getChannelName(cursor.xCoarse));

  std::vector<ImVec2> line(scopePoints);
  for (int i=0; i<channels; i++) {
    const int x=(i%scopeColumns)*width+2, y=scopeTop+(i/scopeColumns)*height;
    const bool muted=e->isChannelMuted(i);
    // the current channel has a pink edge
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
  arcSetHint("X: MUTE   Y: SOLO   Z: ALL ON");
}

// The cursor's channel, which is also the one that X and Y mute and solo.
void FurnaceGUI::arcMoveScope(int x, int y) {
  const int target=cursor.xCoarse+x+y*scopeColumns;
  if (target>=0 && target<e->getTotalChannelCount()) cursor.xCoarse=target;
}
