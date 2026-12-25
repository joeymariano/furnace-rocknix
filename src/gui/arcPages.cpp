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

// More ARC-D pages (see arcTracker.cpp):
//
//   INSTR    one instrument: the whole FM voice on one page
//   MACRO    how volume, pitch and so on change step by step (GENMDDJ's TABLE)
//   PROJECT  the song's name, speed and pattern length
//   FILES    open, save, new

#include "arcTracker.h"
#include "guiConst.h"
#include "../fileutils.h"
#include <algorithm>
#include <ctime>
#ifndef _WIN32
#include <dirent.h>
#endif

// in each algorithm (0 to 7), from which operator on they are all heard:
// 3 is only OP4. Algorithm 4 is the exception: OP2 and OP4.
static const int firstCarrier[8]={3,3,3,3,1,1,1,0};

static const int auditionNote=108; // C-4
static const int maxNameLength=20;
static const Uint32 confirmTime=3000; // ms to press B again after "SURE?"

// --- pages made of fields -------------------------------------------------------

std::vector<ArcField> FurnaceGUI::arcFields() {
  return (arcPage==ARC_PAGE_INSTR)?arcInstrFields():arcProjectFields();
}

ArcField* FurnaceGUI::arcCurrentField(std::vector<ArcField>& fields) {
  if (fields.empty()) return NULL;
  int& current=arcFieldAt[arcPage];
  current=arcClamp(current,(int)fields.size()-1);
  return &fields[current];
}

void FurnaceGUI::drawArcFields(const ArcCanvas& c, std::vector<ArcField>& fields) {
  const ArcField* current=arcCurrentField(fields);
  for (const ArcField& i: fields) {
    const bool selected=(&i==current);
    c.text(i.labelX*cell,i.y*cell,i.label.c_str(),colorDim);
    if (i.text==NULL) {
      c.value(i.x*cell,i.y*cell,i.shown.c_str(),i.color,selected);
      continue;
    }
    // a name: only the letter being changed is marked
    c.text(i.x*cell,i.y*cell,i.text->empty()?"--------":i.text->c_str(),i.text->empty()?colorDim:i.color);
    if (selected) {
      const int letter=MIN(arcLetter,(int)i.text->size());
      const String shown=(letter<(int)i.text->size())?i.text->substr(letter,1):" ";
      c.value((i.x+letter)*cell,i.y*cell,shown.c_str(),i.color,true);
    }
  }
  if (current!=NULL) drawArcHint(c,current->hint);
}

// The closest field in that direction; rows count more than columns.
void FurnaceGUI::arcMoveField(int x, int y) {
  std::vector<ArcField> fields=arcFields();
  const ArcField* from=arcCurrentField(fields);
  if (from==NULL) return;

  int best=-1, bestDistance=0;
  for (size_t i=0; i<fields.size(); i++) {
    const int across=fields[i].x-from->x, down=fields[i].y-from->y;
    const bool ahead=(x!=0)?(down==0 && across*x>0):(down*y>0);
    if (!ahead) continue;
    const int distance=abs(down)*gridCols+abs(across);
    if (best<0 || distance<bestDistance) {
      best=i;
      bestDistance=distance;
    }
  }
  if (best>=0) arcFieldAt[arcPage]=best;
  arcLetter=0;
}

// B + D-pad on a name
void FurnaceGUI::arcChangeText(String& text, int across, int up) {
  static const String letters=" ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_";
  if (across!=0) {
    arcLetter=arcClamp(arcLetter+across,MIN((int)text.size(),maxNameLength-1));
    return;
  }
  if (arcLetter>=(int)text.size()) text.resize(arcLetter+1,' ');
  size_t at=letters.find(toupper((unsigned char)text[arcLetter]));
  if (at==String::npos) at=0;
  text[arcLetter]=letters[(at+up+letters.size())%letters.size()];
  // no invisible spaces at the end
  while (!text.empty() && text.back()==' ') text.pop_back();
}

void FurnaceGUI::arcChangeField(int small, int big) {
  std::vector<ArcField> fields=arcFields();
  ArcField* field=arcCurrentField(fields);
  if (field==NULL) return;
  if (field->text!=NULL) {
    arcChangeText(*field->text,small,big);
    MARK_MODIFIED
  } else if (field->set) {
    const int value=field->value+small+big*field->bigStep;
    field->set(MAX(field->min,MIN(value,field->max)));
    MARK_MODIFIED
  }
  if (arcPage==ARC_PAGE_INSTR) arcInstrumentChanged();
}

void FurnaceGUI::arcTapField() {
  std::vector<ArcField> fields=arcFields();
  ArcField* field=arcCurrentField(fields);
  if (field!=NULL && field->press) {
    field->press();
  } else if (arcPage==ARC_PAGE_INSTR) {
    arcPlayNote(curIns,auditionNote);
  }
}

// --- INSTR ------------------------------------------------------------------------

DivInstrument* FurnaceGUI::arcInstrument() {
  if (curIns<0 || curIns>=(int)e->song.ins.size()) return NULL;
  return e->song.ins[curIns];
}

void FurnaceGUI::arcInstrumentChanged() {
  if (arcInstrument()==NULL) return;
  e->notifyInsChange(curIns);
  arcInsChanged=true;
  MARK_MODIFIED
}

// One undo step for each time B is held, not one for every small change.
void FurnaceGUI::arcRecordInstrumentUndo() {
  if (arcPage!=ARC_PAGE_INSTR && arcPage!=ARC_PAGE_MACRO) return;
  insEditOpen=true; // Furnace only keeps instrument undo while its editor is open
  if (arcInsChanged && !gamepadHeld[ARC_B]) {
    insEditMayBeDirty=true;
    arcInsChanged=false;
  }
}

void FurnaceGUI::arcNewInstrument() {
  const int created=e->addInstrument(cursor.xCoarse);
  if (created<0) {
    arcSay("TOO MANY INSTRUMENTS");
    return;
  }
  setCurIns(created);
  MARK_MODIFIED
  arcSay("NEW INSTRUMENT "+arcHexOr(created,""));
}

static String upperCase(String text) {
  for (char& i: text) i=toupper((unsigned char)i);
  return text;
}

// A field for one byte of an instrument.
static ArcField byteField(const char* label, int labelX, int x, int y, unsigned char& byte, int max, const char* hint) {
  ArcField f;
  f.label=label;
  f.labelX=labelX;
  f.x=x;
  f.y=y;
  f.shown=arcHexOr(byte,"");
  f.value=byte;
  f.max=max;
  f.hint=hint;
  f.bigStep=(max>31)?16:4;
  unsigned char* target=&byte;
  f.set=[target](int value) {
    *target=value;
  };
  return f;
}

// One row of the operator table: the same setting for all four operators.
struct OperatorSetting {
  const char* label;
  unsigned char DivInstrumentFM::Operator::*byte;
  int max;
  const char* hint;
};
static const OperatorSetting operatorSettings[]={
  {"AR", &DivInstrumentFM::Operator::ar, 31, "ATTACK: HIGHER IS FASTER"},
  {"DR", &DivInstrumentFM::Operator::dr, 31, "DECAY: HIGHER IS FASTER"},
  {"SL", &DivInstrumentFM::Operator::sl, 15, "SUSTAIN: HIGHER IS QUIETER"},
  {"D2R", &DivInstrumentFM::Operator::d2r, 31, "FADE WHILE HELD: HIGHER IS FASTER"},
  {"RR", &DivInstrumentFM::Operator::rr, 15, "RELEASE: HIGHER IS FASTER"},
  {"TL", &DivInstrumentFM::Operator::tl, 127, "LEVEL: 00 IS LOUDEST"},
  {"MUL", &DivInstrumentFM::Operator::mult, 15, "MULTIPLY THE PITCH"},
  {"DT", &DivInstrumentFM::Operator::dt, 7, "DETUNE: 03 IS NONE"},
  {"RS", &DivInstrumentFM::Operator::rs, 3, "FASTER ENVELOPE ON HIGH NOTES"},
  {"AM", &DivInstrumentFM::Operator::am, 1, "LFO CHANGES THE LEVEL (WITH AMS)"},
  {"SSG", &DivInstrumentFM::Operator::ssgEnv, 15, "SSG ENVELOPE: 08 AND UP IS ON"}
};
static const int operatorX=8, operatorWidth=6, operatorTop=12;

static bool isCarrier(int alg, int op) {
  if (alg==4 && op==2) return false;
  return op>=firstCarrier[alg];
}

static bool isFourOperatorFM(const DivInstrument* ins) {
  return ins->type==DIV_INS_FM;
}

std::vector<ArcField> FurnaceGUI::arcInstrFields() {
  std::vector<ArcField> fields;
  ArcField add;
  add.labelX=add.x=15;
  add.y=4;
  add.shown="NEW";
  add.hint="B: NEW INSTRUMENT FOR THIS CHANNEL";
  add.press=[this]() {
    arcNewInstrument();
  };

  DivInstrument* ins=arcInstrument();
  if (ins==NULL) {
    fields.push_back(add);
    return fields;
  }

  ArcField number;
  number.labelX=1;
  number.x=6;
  number.y=2;
  number.label="INST";
  number.shown=arcHexOr(curIns,"");
  number.color=colorCyan;
  number.value=curIns;
  number.max=(int)e->song.ins.size()-1;
  number.hint="HOLD B: CHOOSE   B: LISTEN";
  number.set=[this](int value) {
    setCurIns(value);
  };
  fields.push_back(number);

  ArcField name;
  name.labelX=name.x=9;
  name.y=2;
  name.text=&ins->name;
  name.hint="HOLD B: L/R LETTER, UP/DOWN CHANGE";
  fields.push_back(name);

  fields.push_back(add);

  ArcField clone=add;
  clone.labelX=clone.x=20;
  clone.shown="CLONE";
  clone.hint="B: COPY TO A NEW INSTRUMENT";
  clone.press=[this]() {
    doAction(GUI_ACTION_INS_LIST_DUPLICATE);
    arcSay("CLONED TO "+arcHexOr(curIns,""));
  };
  fields.push_back(clone);

  if (!isFourOperatorFM(ins)) return fields;

  DivInstrumentFM& fm=ins->fm;
  fields.push_back(byteField("ALG",1,5,6,fm.alg,7,"ALGORITHM: HOW THE 4 CONNECT"));
  fields.push_back(byteField("FB",9,12,6,fm.fb,7,"FEEDBACK OF OPERATOR 1"));
  fields.push_back(byteField("FMS",16,20,6,fm.fms,7,"LFO CHANGES THE PITCH"));
  fields.push_back(byteField("AMS",24,28,6,fm.ams,3,"LFO CHANGES THE LEVEL"));

  int y=operatorTop+1;
  for (const OperatorSetting& i: operatorSettings) {
    for (int op=0; op<4; op++) {
      unsigned char& byte=fm.op[opOrder[op]].*(i.byte);
      ArcField f=byteField(op==0?i.label:"",1,operatorX+op*operatorWidth,y,byte,i.max,i.hint);
      if (i.byte==&DivInstrumentFM::Operator::tl) f.color=colorYellow;
      fields.push_back(f);
    }
    y++;
  }
  return fields;
}

void FurnaceGUI::drawArcInstr(const ArcCanvas& c) {
  std::vector<ArcField> fields=arcInstrFields();
  DivInstrument* ins=arcInstrument();
  drawArcTitle(c,"INSTR",ins==NULL?"--":arcHexOr(curIns,""),ins==NULL?"NO INSTRUMENTS YET":ins->name);
  if (ins==NULL) {
    drawArcFields(c,fields);
    return;
  }

  const char* typeName=(ins->type<DIV_INS_MAX)?insTypes[ins->type][0]:"?";
  c.text(cell,4*cell,upperCase(typeName).substr(0,12).c_str(),colorPurple);

  if (isFourOperatorFM(ins)) {
    const DivInstrumentFM& fm=ins->fm;
    ImGui::SetCursorScreenPos(c.at(cell,7*cell+4));
    drawAlgorithm(fm.alg,FM_ALGS_4OP,ImVec2(32*cell*c.scale,4*cell*c.scale));

    const int envelopeY=(operatorTop+1)*cell+(int)(sizeof(operatorSettings)/sizeof(operatorSettings[0]))*cell+2;
    for (int i=0; i<4; i++) {
      const DivInstrumentFM::Operator& op=fm.op[opOrder[i]];
      const int x=(operatorX+i*operatorWidth)*cell;
      // same colors as the drawing: pink ones are heard, cyan ones shape them
      c.text(x,operatorTop*cell,fmt::sprintf("OP%d",i+1).c_str(),isCarrier(fm.alg&7,i)?colorPink:colorCyan);
      ImGui::SetCursorScreenPos(c.at(x-4,envelopeY));
      ImGui::PushID(i);
      drawFMEnv(op.tl,op.ar,op.dr,op.d2r,op.rr,op.sl,0,0,0,127,31,15,ImVec2((operatorWidth*cell-4)*c.scale,3*cell*c.scale),ins->type);
      ImGui::PopID();
    }
  } else {
    c.text(cell,8*cell,"THIS SOUND IS SHAPED ON THE",colorText);
    c.text(cell,9*cell,"MACRO PAGE:  C+>",colorText);
  }
  drawArcFields(c,fields);
}

// --- MACRO ------------------------------------------------------------------------

static const int macroTop=listTop, macroX=5, macroWidth=7;
static const int fixedNote=1<<30; // marks an arpeggio step as a note, not a distance

struct MacroColumn {
  const char* label;
  DivInstrumentMacro* macro;
  int min, max, bigStep;
  const char* hint;
};

static std::vector<MacroColumn> macroColumns(DivInstrument* ins) {
  const bool isFM=isFourOperatorFM(ins);
  std::vector<MacroColumn> columns;
  columns.push_back({"VOL",&ins->std.volMacro,0,isFM?127:15,isFM?16:4,"VOLUME"});
  columns.push_back({"ARP",&ins->std.arpMacro,-120,120,12,"SEMITONES UP OR DOWN"});
  columns.push_back({"PIT",&ins->std.pitchMacro,-2048,2047,16,"FINE PITCH"});
  if (ins->type==DIV_INS_STD) {
    columns.push_back({"NOI",&ins->std.dutyMacro,0,3,1,"NOISE: 1 NOISE, 0 BUZZ"});
  }
  return columns;
}

// Furnace can also make a macro from an envelope or an LFO instead of steps.
static bool hasSteps(const DivInstrumentMacro* macro) {
  return (macro->open&6)==0;
}

static bool isFixedNote(const MacroColumn& column, int value) {
  return column.min==-120 && ((value^(value>>1))&fixedNote);
}

static String macroStepText(const MacroColumn& column, int value) {
  if (isFixedNote(column,value)) return fmt::sprintf("=%d",value^fixedNote);
  return fmt::sprintf("%d",value);
}

void FurnaceGUI::drawArcMacro(const ArcCanvas& c) {
  DivInstrument* ins=arcInstrument();
  drawArcTitle(c,"MACRO",ins==NULL?"--":arcHexOr(curIns,""),ins==NULL?"":ins->name);
  if (ins==NULL) {
    drawArcHint(c,"MAKE AN INSTRUMENT FIRST: C+LEFT");
    return;
  }

  const std::vector<MacroColumn> columns=macroColumns(ins);
  arcMacroColumn=arcClamp(arcMacroColumn,(int)columns.size()-1);
  const int firstRow=arcFirstRowShown(arcMacroRow,255);

  for (int line=0; line<listRows; line++) arcDrawRowNumber(c,line,firstRow+line,4);
  for (size_t i=0; i<columns.size(); i++) {
    const DivInstrumentMacro* macro=columns[i].macro;
    const int x=(macroX+(int)i*macroWidth)*cell;
    c.text(x,2*cell,columns[i].label,colorCyan);
    if (i%2==0) c.box(x-3,macroTop*cell-4,macroWidth*cell-2,listRows*cell+4,colorShade);
    for (int line=0; line<listRows; line++) {
      const int row=firstRow+line, y=(macroTop+line)*cell;
      const bool filled=hasSteps(macro) && row<macro->len;
      const bool selected=((int)i==arcMacroColumn && row==arcMacroRow);
      const String shown=filled?macroStepText(columns[i],macro->val[row]):(hasSteps(macro)?"--":"AUTO");
      c.value(x,y,shown.c_str(),filled?colorText:colorDim,selected);
      if (filled && row==macro->loop) c.text(x+5*cell+2,y,"@",colorGreen);
    }
  }

  const DivInstrumentMacro* macro=columns[arcMacroColumn].macro;
  if (!hasSteps(macro)) {
    drawArcHint(c,"MADE FROM AN ENVELOPE OR LFO");
  } else if (arcMacroRow>=macro->len) {
    drawArcHint(c,String(columns[arcMacroColumn].hint)+"   B: ADD STEPS");
  } else {
    drawArcHint(c,"HOLD B: CHANGE  B,B: LOOP  B+C: END");
  }
}

void FurnaceGUI::arcMoveMacro(int x, int y) {
  arcMacroColumn=MAX(0,arcMacroColumn+x);
  arcMacroRow=arcClamp(arcMacroRow+y,254);
}

DivInstrumentMacro* FurnaceGUI::arcCurrentMacro() {
  DivInstrument* ins=arcInstrument();
  if (ins==NULL) return NULL;
  const std::vector<MacroColumn> columns=macroColumns(ins);
  DivInstrumentMacro* macro=columns[arcClamp(arcMacroColumn,(int)columns.size()-1)].macro;
  return hasSteps(macro)?macro:NULL;
}

// B past the end: steps up to here. B twice on a step: the loop starts there.
void FurnaceGUI::arcTapMacro() {
  DivInstrumentMacro* macro=arcCurrentMacro();
  if (macro==NULL) return;
  const Uint32 now=SDL_GetTicks();
  const bool doubleTap=(arcTapAt!=0 && now-arcTapAt<arcDoubleTapTime);
  const int row=arcMacroRow;

  if (row>=macro->len) {
    // a new volume macro starts at full volume: at 0 there's nothing to hear
    const MacroColumn volume=macroColumns(arcInstrument())[0];
    const int first=(macro==volume.macro)?volume.max:0;
    e->lockEngine([macro,row,first]() {
      const int last=(macro->len>0)?macro->val[macro->len-1]:first;
      for (int i=macro->len; i<=row; i++) macro->val[i]=last;
      macro->len=row+1;
    });
    arcInstrumentChanged();
  } else if (doubleTap) {
    macro->loop=(macro->loop==row)?255:row;
    arcInstrumentChanged();
  }
  arcTapAt=doubleTap?0:now;
  arcPlayNote(curIns,auditionNote);
}

void FurnaceGUI::arcChangeMacro(int small, int big) {
  DivInstrumentMacro* macro=arcCurrentMacro();
  if (macro==NULL || arcMacroRow>=macro->len) return;
  const std::vector<MacroColumn> columns=macroColumns(arcInstrument());
  const MacroColumn& column=columns[arcClamp(arcMacroColumn,(int)columns.size()-1)];

  int& step=macro->val[arcMacroRow];
  const bool fixed=isFixedNote(column,step);
  const int value=(fixed?(step^fixedNote):step)+small+big*column.bigStep;
  const int lowest=fixed?0:column.min;
  const int changed=MAX(lowest,MIN(value,column.max));
  step=fixed?(changed^fixedNote):changed;
  arcInstrumentChanged();
}

// The macro ends before this step.
void FurnaceGUI::arcCutMacro() {
  DivInstrumentMacro* macro=arcCurrentMacro();
  if (macro==NULL || arcMacroRow>=macro->len) return;
  const int row=arcMacroRow;
  e->lockEngine([macro,row]() {
    macro->len=row;
    if (macro->loop>=row) macro->loop=255;
    if (macro->rel>=row) macro->rel=255;
  });
  arcInstrumentChanged();
}

// --- PROJECT ----------------------------------------------------------------------

std::vector<ArcField> FurnaceGUI::arcProjectFields() {
  std::vector<ArcField> fields;
  DivSubSong* sub=e->curSubSong;
  int y=4;

  const auto addName=[&](const char* label, String& text) {
    ArcField f;
    f.label=label;
    f.labelX=1;
    f.x=12;
    f.y=y;
    f.text=&text;
    f.hint="HOLD B: L/R LETTER, UP/DOWN CHANGE";
    fields.push_back(f);
    y+=2;
  };
  const auto addNumber=[&](const char* label, int value, int min, int max, int bigStep, const char* hint, const std::function<void(int)>& set) {
    ArcField f;
    f.label=label;
    f.labelX=1;
    f.x=12;
    f.y=y;
    f.value=value;
    f.min=min;
    f.max=max;
    f.bigStep=bigStep;
    f.shown=fmt::sprintf("%d",value);
    f.hint=hint;
    f.set=[this,set](int changed) {
      e->lockEngine([set,changed]() {
        set(changed);
      });
      recalcTimestamps=true;
    };
    fields.push_back(f);
    y+=2;
  };

  addName("SONG",e->song.name);
  addName("AUTHOR",e->song.author);
  y++;
  for (int i=0; i<MIN(2,(int)sub->speeds.len); i++) {
    addNumber(i==0?"SPEED":"SPEED 2",sub->speeds.val[i],1,255,4,"TICKS PER ROW: LOWER IS FASTER",[sub,i](int value) {
      sub->speeds.val[i]=value;
    });
  }
  addNumber("SWING",sub->speeds.len>1?1:0,0,1,1,"1: EVERY OTHER ROW USES SPEED 2",[sub](int value) {
    if (value==1 && sub->speeds.len<2) sub->speeds.val[1]=sub->speeds.val[0];
    sub->speeds.len=value+1;
  });
  addNumber("TEMPO N",sub->virtualTempoN,1,255,10,"FINE TEMPO: LOWER IS SLOWER",[sub](int value) {
    sub->virtualTempoN=value;
  });
  addNumber("TEMPO D",sub->virtualTempoD,1,255,10,"FINE TEMPO: N DIVIDED BY D",[sub](int value) {
    sub->virtualTempoD=value;
  });
  y++;
  addNumber("ROWS",sub->patLen,1,DIV_MAX_PATTERNS,16,"ROWS IN EVERY PATTERN",[sub](int value) {
    sub->patLen=value;
  });
  addNumber("BEAT",sub->hilightA,1,64,4,"ROWS IN A BEAT",[sub](int value) {
    sub->hilightA=value;
  });
  return fields;
}

void FurnaceGUI::drawArcProject(const ArcCanvas& c) {
  std::vector<ArcField> fields=arcProjectFields();
  drawArcTitle(c,"PROJECT","","");
  drawArcFields(c,fields);
}

// --- FILES ------------------------------------------------------------------------

static const int fileNameLength=24;

struct FileAction {
  const char* label;
  const char* hint;
};
static const FileAction fileActions[]={
  {"OPEN","B: OPEN THIS SONG"},
  {"SAVE","B: SAVE YOUR SONG HERE"},
  {"NEW","B: START AN EMPTY SONG"},
  {"BACK","B: CLOSE THIS MENU"}
};
enum FileActions {
  FILE_OPEN=0,
  FILE_SAVE,
  FILE_NEW,
  FILE_BACK,
  FILE_ACTION_COUNT
};

static bool endsWith(const String& text, const String& end) {
  return text.size()>=end.size() && text.compare(text.size()-end.size(),end.size(),end)==0;
}

static bool isFolder(const String& name) {
  return endsWith(name,"/");
}

// Folders first, then songs. The row after the last one is a new, empty slot.
void FurnaceGUI::arcListFiles() {
  std::vector<String> folders, songs;
  if (arcFolder.empty()) arcFolder=workingDirSong;
  if (!endsWith(arcFolder,"/")) arcFolder+='/';

#ifndef _WIN32
  DIR* dir=opendir(arcFolder.c_str());
  if (dir!=NULL) {
    while (struct dirent* next=readdir(dir)) {
      const String name=next->d_name;
      if (name[0]=='.') continue;
      if (dirExists((arcFolder+name).c_str())) {
        folders.push_back(name+"/");
      } else if (endsWith(name,".fur") || endsWith(name,".dmf")) {
        songs.push_back(name);
      }
    }
    closedir(dir);
  }
#endif

  const auto byName=[](const String& a, const String& b) {
    return upperCase(a)<upperCase(b);
  };
  std::sort(folders.begin(),folders.end(),byName);
  std::sort(songs.begin(),songs.end(),byName);

  arcFiles.clear();
  if (arcFolder!="/") arcFiles.push_back("../");
  arcFiles.insert(arcFiles.end(),folders.begin(),folders.end());
  arcFiles.insert(arcFiles.end(),songs.begin(),songs.end());
  // start on the song that's open
  arcFileRow=(int)arcFiles.size();
  for (size_t i=0; i<arcFiles.size(); i++) {
    if (arcFolder+arcFiles[i]==curFileName) arcFileRow=i;
  }
  arcFilesMenu=false;
}

bool FurnaceGUI::arcOnNewFile() {
  return arcFileRow>=(int)arcFiles.size();
}

void FurnaceGUI::drawArcFiles(const ArcCanvas& c) {
  const size_t slash=curFileName.rfind('/');
  const String openSong=(slash==String::npos)?curFileName:curFileName.substr(slash+1);
  drawArcTitle(c,"FILES",modified?"*":"",openSong.empty()?"NOT SAVED YET":openSong);
  c.text(cell,2*cell,arcFolder.size()>32?arcFolder.substr(arcFolder.size()-32).c_str():arcFolder.c_str(),colorDim);

  const int firstRow=arcFirstRowShown(arcFileRow,(int)arcFiles.size()+1);
  for (int line=0; line<listRows; line++) {
    const int row=firstRow+line, y=(listTop+line)*cell;
    if (row>(int)arcFiles.size()) break;
    const bool selected=(row==arcFileRow);
    if (row<(int)arcFiles.size()) {
      const String& name=arcFiles[row];
      const bool isOpen=(arcFolder+name==curFileName);
      c.value(2*cell,y,name.substr(0,fileNameLength).c_str(),
        isFolder(name)?colorPurple:(isOpen?colorGreen:colorText),selected);
      continue;
    }
    // the new slot: its name is typed letter by letter
    c.text(2*cell,y,arcNewName.empty()?"(NEW FILE)":arcNewName.c_str(),arcNewName.empty()?colorDim:colorYellow);
    if (selected) {
      const String letter=(arcLetter<(int)arcNewName.size())?arcNewName.substr(arcLetter,1):(arcNewName.empty()?"(":" ");
      c.value((2+arcLetter)*cell,y,letter.c_str(),colorYellow,true);
    }
  }

  if (arcFilesMenu) {
    const int x=24*cell, y=8*cell;
    c.box(x-4,y-4,9*cell,(FILE_ACTION_COUNT*2)*cell+4,colorPurple);
    c.box(x-3,y-3,9*cell-2,(FILE_ACTION_COUNT*2)*cell+2,colorPanel);
    for (int i=0; i<FILE_ACTION_COUNT; i++) {
      c.value(x+4,y+4+i*2*cell,fileActions[i].label,colorText,i==arcFilesAction);
    }
    drawArcHint(c,arcFileConfirming()?arcFileQuestion():fileActions[arcFilesAction].hint);
  } else if (arcOnNewFile()) {
    drawArcHint(c,"HOLD B: NAME IT   C+B: SAVE, NEW");
  } else if (isFolder(arcFiles[arcFileRow])) {
    drawArcHint(c,"B: OPEN FOLDER");
  } else {
    drawArcHint(c,"C+B: OPEN, SAVE, NEW");
  }
}

void FurnaceGUI::arcMoveFiles(int y) {
  arcFileConfirmUntil=0;
  if (arcFilesMenu) {
    arcFilesAction=arcClamp(arcFilesAction+y,FILE_ACTION_COUNT-1);
    return;
  }
  arcFileRow=arcClamp(arcFileRow+y,(int)arcFiles.size());
  arcLetter=0;
}

void FurnaceGUI::arcChangeFileName(int small, int big) {
  if (!arcFilesMenu && arcOnNewFile()) arcChangeText(arcNewName,small,big);
}

void FurnaceGUI::arcOpenFilesMenu() {
  arcFilesMenu=!arcFilesMenu;
  arcFileConfirmUntil=0;
  // what's most likely wanted here; never something that loses work
  arcFilesAction=arcOnNewFile()?FILE_SAVE:FILE_OPEN;
}

bool FurnaceGUI::arcFileConfirming() {
  return arcFileConfirmUntil!=0 && !SDL_TICKS_PASSED(SDL_GetTicks(),arcFileConfirmUntil);
}

// What would be lost by going on, or nothing.
String FurnaceGUI::arcFileQuestion() {
  if (arcFilesAction==FILE_SAVE) {
    const bool ownFile=!arcOnNewFile() && arcFolder+arcFiles[arcFileRow]==curFileName;
    return (fileExists(arcFilePath().c_str())==1 && !ownFile)?"REPLACE THAT SONG? B: SURE":"";
  }
  return modified?"LOSE UNSAVED CHANGES? B: SURE":"";
}

// The song under the cursor, or the new one being named.
String FurnaceGUI::arcFilePath() {
  if (!arcOnNewFile()) return arcFolder+arcFiles[arcFileRow];
  String name=arcNewName;
  if (name.empty()) {
    // no name: the date and time, so nothing is ever replaced
    char now[32];
    const time_t seconds=time(NULL);
    strftime(now,sizeof(now),"SONG-%m%d-%H%M%S",localtime(&seconds));
    name=now;
  }
  return arcFolder+name+".fur";
}

void FurnaceGUI::arcTapFiles() {
  if (!arcFilesMenu) {
    if (arcOnNewFile() || !isFolder(arcFiles[arcFileRow])) return;
    const String& name=arcFiles[arcFileRow];
    if (name=="../") {
      arcFolder=arcFolder.substr(0,arcFolder.rfind('/',arcFolder.size()-2)+1);
    } else {
      arcFolder+=name;
    }
    arcListFiles();
    return;
  }

  const bool needsFile=(arcFilesAction==FILE_OPEN || arcFilesAction==FILE_SAVE);
  if (needsFile && !arcOnNewFile() && isFolder(arcFiles[arcFileRow])) {
    arcSay("THAT'S A FOLDER");
    return;
  }
  if (arcFilesAction!=FILE_BACK && !arcFileConfirming() && arcFileQuestion()!="") {
    arcFileConfirmUntil=SDL_GetTicks()+confirmTime;
    return;
  }
  arcFileConfirmUntil=0;
  arcFilesMenu=false;

  switch (arcFilesAction) {
    case FILE_OPEN: arcOpenSong(); break;
    case FILE_SAVE: arcSaveSong(); break;
    case FILE_NEW: arcNewSong(); break;
  }
}

void FurnaceGUI::arcOpenSong() {
  if (arcOnNewFile()) {
    arcSay("PICK A SONG FIRST");
    return;
  }
  if (load(arcFilePath())>0) {
    arcSay("COULD NOT OPEN IT");
    return;
  }
  arcSongRow=0;
  arcSay("OPENED");
}

void FurnaceGUI::arcSaveSong() {
  const String path=arcFilePath();
  if (!endsWith(path,".fur")) {
    arcSay("SAVE THIS ONE AS A NEW FILE");
    return;
  }
  if (save(path,0)>0) {
    arcSay("COULD NOT SAVE!");
    return;
  }
  arcNewName="";
  arcLetter=0;
  arcListFiles();
  arcSay("SAVED");
}

void FurnaceGUI::arcNewSong() {
  e->createNewFromDefaults();
  load(""); // without a file, this only resets the editor
  arcSongRow=0;
  arcListFiles();
  arcSay("NEW SONG");
}
