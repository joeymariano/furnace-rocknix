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
//
// and what all pages made of fields share.

#include "arcTracker.h"
#include "guiConst.h"
#include <algorithm>

// in each algorithm (0 to 7), from which operator on they are all heard:
// 3 is only OP4. Algorithm 4 is the exception: OP2 and OP4.
static const int firstCarrier[8]={3,3,3,3,1,1,1,0};

static const int maxNameLength=20;

// --- pages made of fields -------------------------------------------------------

// A value: B + D-pad changes it, and "set" gets the new one.
ArcField arcNumberField(const char* label, int labelX, int x, int y, const String& shown, int value, int min, int max, int bigStep, const char* hint, const std::function<void(int)>& set) {
  ArcField f;
  f.label=label;
  f.labelX=labelX;
  f.x=x;
  f.y=y;
  f.shown=shown;
  f.value=value;
  f.min=min;
  f.max=max;
  f.bigStep=bigStep;
  f.hint=hint;
  f.set=set;
  return f;
}

// Something to press: B runs "press".
ArcField arcButtonField(const char* label, int x, int y, const char* hint, const std::function<void()>& press) {
  ArcField f;
  f.labelX=f.x=x;
  f.y=y;
  f.shown=label;
  f.hint=hint;
  f.press=press;
  return f;
}

// A text: B + left/right picks a letter, B + up/down changes it.
ArcField arcNameField(const char* label, int labelX, int x, int y, String& text) {
  ArcField f;
  f.label=label;
  f.labelX=labelX;
  f.x=x;
  f.y=y;
  f.text=&text;
  f.hint="HOLD B: L/R LETTER, UP/DOWN CHANGE";
  return f;
}

// The fields of the page on screen. They're made anew each time, from the song as it is
// now, so they can never be out of date.
std::vector<ArcField> FurnaceGUI::arcFields() {
  switch (arcPage) {
    case ARC_PAGE_INSTR: return arcInstrFields();
    case ARC_PAGE_PROJECT: return arcProjectFields();
    case ARC_PAGE_OPTIONS: return arcOptionFields();
    case ARC_PAGE_SAMPLE: return arcSampleFields();
    case ARC_PAGE_WAVE: return arcWaveFields();
    default: return {};
  }
}

// The one under the cursor. A list can get shorter, so it checks.
ArcField* FurnaceGUI::arcCurrentField(std::vector<ArcField>& fields) {
  if (fields.empty()) return NULL;
  int& current=arcFieldAt[arcPage];
  current=arcClamp(current,(int)fields.size()-1);
  return &fields[current];
}

// Draws them all, and the hint of the one under the cursor.
void FurnaceGUI::drawArcFields(const ArcCanvas& c, std::vector<ArcField>& fields) {
  const ArcField* current=arcCurrentField(fields);
  for (const ArcField& i: fields) {
    const bool selected=(&i==current);
    c.text(i.labelX*cell,i.y*cell,i.label.c_str(),arcColors.dim);
    if (i.text==NULL) {
      c.value(i.x*cell,i.y*cell,i.shown.c_str(),i.color,selected);
      continue;
    }
    // a name: only the letter being changed is marked
    c.text(i.x*cell,i.y*cell,i.text->empty()?"--------":i.text->c_str(),i.text->empty()?arcColors.dim:i.color);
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

// B + D-pad: small is left/right, big is up/down.
void FurnaceGUI::arcChangeField(int small, int big) {
  std::vector<ArcField> fields=arcFields();
  ArcField* field=arcCurrentField(fields);
  if (field==NULL) return;
  if (field->text!=NULL) {
    arcChangeText(*field->text,small,big);
  } else if (field->set) {
    const int value=field->value+small*field->step+big*field->bigStep;
    field->set(MAX(field->min,MIN(value,field->max)));
  } else {
    return;
  }
  if (!field->inSong) return;
  MARK_MODIFIED
  if (arcPage==ARC_PAGE_INSTR) arcInstrumentChanged();
}

// B: presses a button. On a value, plays the sound.
void FurnaceGUI::arcTapField() {
  std::vector<ArcField> fields=arcFields();
  ArcField* field=arcCurrentField(fields);
  if (field!=NULL && field->press) {
    field->press();
  } else if (arcPage==ARC_PAGE_INSTR) {
    arcPlayNote(curIns,arcAuditionNote);
  } else if (arcPage==ARC_PAGE_SAMPLE) {
    arcPlaySample();
  } else if (arcPage==ARC_PAGE_WAVE) {
    arcPlayWave();
  }
}

// --- INSTR ------------------------------------------------------------------------

// The current one, or NULL if the song has none.
DivInstrument* FurnaceGUI::arcInstrument() {
  if (curIns<0 || curIns>=(int)e->song.ins.size()) return NULL;
  return e->song.ins[curIns];
}

// After every change: the chips have to hear about it, and undo needs a step.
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

// Furnace picks the type that fits the cursor's channel.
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

// A field for one byte of an instrument.
static ArcField byteField(const char* label, int labelX, int x, int y, unsigned char& byte, int max, const char* hint) {
  unsigned char* target=&byte;
  return arcNumberField(label,labelX,x,y,arcHexOr(byte,""),byte,0,max,(max>31)?16:4,hint,[target](int value) {
    *target=value;
  });
}

// The SSG envelope is one of eight shapes, 08 to 0F. Everything below 08 is off, so
// that's one step here.
static ArcField ssgField(const char* label, int labelX, int x, int y, unsigned char& byte, const char* hint) {
  static const int firstShape=8;
  unsigned char* target=&byte;
  const bool on=(byte>=firstShape);
  return arcNumberField(label,labelX,x,y,on?arcHexOr(byte,""):"--",on?(byte-firstShape+1):0,0,8,4,hint,[target](int value) {
    *target=(value==0)?0:(value-1+firstShape);
  });
}

// One row of the operator table: the same setting for all four operators. On the page,
// they're in this order (Joey's, 2026-12-26).
struct OperatorSetting {
  const char* label;
  unsigned char DivInstrumentFM::Operator::*byte;
  int max;
  const char* hint;
};
static const OperatorSetting operatorSettings[]={
  {"TL", &DivInstrumentFM::Operator::tl, 127, "LEVEL: 00 IS LOUDEST"},
  {"MUL", &DivInstrumentFM::Operator::mult, 15, "MULTIPLY THE PITCH"},
  {"DT", &DivInstrumentFM::Operator::dt, 6, "DETUNE: 03 IS NONE"}, // 07 is none again
  {"AR", &DivInstrumentFM::Operator::ar, 31, "ATTACK: HIGHER IS FASTER"},
  {"DR", &DivInstrumentFM::Operator::dr, 31, "DECAY: HIGHER IS FASTER"},
  {"SL", &DivInstrumentFM::Operator::sl, 15, "SUSTAIN: HIGHER IS QUIETER"},
  {"D2R", &DivInstrumentFM::Operator::d2r, 31, "FADE WHILE HELD: HIGHER IS FASTER"},
  {"RR", &DivInstrumentFM::Operator::rr, 15, "RELEASE: HIGHER IS FASTER"},
  {"RS", &DivInstrumentFM::Operator::rs, 3, "FASTER ENVELOPE ON HIGH NOTES"},
  {"AM", &DivInstrumentFM::Operator::am, 1, "LFO CHANGES THE LEVEL (WITH AMS)"},
  {"SSG", &DivInstrumentFM::Operator::ssgEnv, 15, "SSG ENVELOPE: 08-0F ARE ITS SHAPES"}
};
static const int operatorSettingCount=sizeof(operatorSettings)/sizeof(operatorSettings[0]);
static const int envelopeFirst=3, envelopeLast=7; // AR to RR in that list: they get a band behind them
static const int operatorX=10, operatorWidth=6, operatorTop=12;
static const int kitTop=10; // the row of a drum kit's first note
static const int kitLowestNote=60; // C-0

// Whether an operator is heard itself, instead of shaping another one.
static bool isCarrier(int alg, int op) {
  if (alg==4 && op==2) return false;
  return op>=firstCarrier[alg];
}

// The Genesis's FM. INSTR has no page for other FM chips yet.
static bool isFourOperatorFM(const DivInstrument* ins) {
  return ins->type==DIV_INS_FM;
}

// A sampled sound: on the Genesis, it plays on FM6.
static bool isSampleInstrument(const DivInstrument* ins) {
  return ins->type==DIV_INS_AMIGA;
}

// Game Boy, PC Engine, Virtual Boy...: the sound is a wave from the WAVE page.
static bool isWaveInstrument(const DivInstrument* ins) {
  switch (ins->type) {
    case DIV_INS_GB:
    case DIV_INS_PCE:
    case DIV_INS_VBOY:
    case DIV_INS_SWAN:
    case DIV_INS_N163:
    case DIV_INS_FDS:
    case DIV_INS_SCC:
    case DIV_INS_NAMCO:
      return true;
    default:
      return false;
  }
}

// Our own names for what the Genesis has, Furnace's for the rest.
static String typeName(DivInstrumentType type) {
  switch (type) {
    case DIV_INS_FM: return "FM";
    case DIV_INS_STD: return "PSG";
    case DIV_INS_AMIGA: return "SAMPLE";
    default: return (type<DIV_INS_MAX)?arcUpperCase(insTypes[type][0]).substr(0,12):"?";
  }
}

// FM, PSG or sample: whatever the song's chips can play. The settings of the
// other types stay in the instrument, so switching back loses nothing.
ArcField FurnaceGUI::arcInstrTypeField(DivInstrument* ins) {
  const std::vector<DivInstrumentType> types=e->getPossibleInsTypes();
  const int current=std::find(types.begin(),types.end(),ins->type)-types.begin();

  String channels;
  for (int i=0; i<e->song.chans; i++) {
    if (e->getPreferInsType(i)!=ins->type && e->getPreferInsSecondType(i)!=ins->type) continue;
    channels+=String(" ")+e->getChannelShortName(i);
  }
  const String hint="HOLD B: TYPE  ON"+(channels.empty()?" NO CHANNEL":channels);

  ArcField field=arcNumberField("",1,1,4,typeName(ins->type),current,0,(int)types.size()-1,1,hint.c_str(),[this,ins,types](int value) {
    ins->type=types[value];
    if (isSampleInstrument(ins) && ins->amiga.initSample<0 && !e->song.sample.empty()) ins->amiga.initSample=0;
  });
  field.color=arcColors.purple;
  return field;
}

// What all instruments have, then what this type has.
std::vector<ArcField> FurnaceGUI::arcInstrFields() {
  std::vector<ArcField> fields;
  const ArcField add=arcButtonField("NEW",14,4,"B: NEW INSTRUMENT FOR THIS CHANNEL",[this]() {
    arcNewInstrument();
  });

  DivInstrument* ins=arcInstrument();
  if (ins==NULL) {
    fields.push_back(add);
    return fields;
  }

  ArcField number=arcNumberField("INST",1,6,2,arcHexOr(curIns,""),curIns,0,(int)e->song.ins.size()-1,16,"HOLD B: CHOOSE   B: LISTEN",[this](int value) {
    setCurIns(value);
  });
  number.color=arcColors.cyan;
  number.inSong=false;
  fields.push_back(number);
  fields.push_back(arcNameField("",9,9,2,ins->name));
  fields.push_back(arcInstrTypeField(ins));
  fields.push_back(add);
  fields.push_back(arcButtonField("CLONE",18,4,"B: COPY TO A NEW INSTRUMENT",[this]() {
    doAction(GUI_ACTION_INS_LIST_DUPLICATE);
    arcSay("CLONED TO "+arcHexOr(curIns,""));
  }));
  fields.push_back(arcButtonField("OPEN",24,4,"B: OPEN A FILE OVER THIS ONE",[this]() {
    arcShowSoundFiles(ARC_FILES_INSTRUMENTS,true);
  }));
  fields.push_back(arcButtonField("SAVE",29,4,"B: SAVE IT TO A FILE",[this]() {
    arcSaveSound(ARC_FILES_INSTRUMENTS);
  }));

  if (isSampleInstrument(ins)) arcAddSampleInstrumentFields(fields,ins);
  if (isWaveInstrument(ins)) {
    // Furnace keeps an instrument's wave as the first step of its wave macro
    DivInstrumentMacro& waves=ins->std.waveMacro;
    const int wave=(waves.len>0)?waves.val[0]:0;
    fields.push_back(arcNumberField("WAVE",1,9,6,e->song.wave.empty()?"--":arcHexOr(wave,""),wave,0,MAX(0,(int)e->song.wave.size()-1),16,"HOLD B: CHOOSE   B: LISTEN",[&waves](int value) {
      if (waves.len==0) waves.len=1;
      waves.val[0]=value;
    }));
  }
  if (!isFourOperatorFM(ins)) return fields;

  DivInstrumentFM& fm=ins->fm;
  fields.push_back(byteField("ALG",1,5,6,fm.alg,7,"ALGORITHM: HOW THE 4 CONNECT"));
  fields.push_back(byteField("FB",10,13,6,fm.fb,7,"FEEDBACK OF OPERATOR 1"));
  fields.push_back(byteField("FMS",18,22,6,fm.fms,7,"LFO CHANGES THE PITCH"));
  fields.push_back(byteField("AMS",27,31,6,fm.ams,3,"LFO CHANGES THE LEVEL"));

  int y=operatorTop+1;
  for (const OperatorSetting& i: operatorSettings) {
    for (int op=0; op<4; op++) {
      unsigned char& byte=fm.op[opOrder[op]].*(i.byte);
      const char* label=(op==0)?i.label:"";
      const int x=operatorX+op*operatorWidth;
      const bool isSSG=(i.byte==&DivInstrumentFM::Operator::ssgEnv);
      ArcField f=isSSG?ssgField(label,1,x,y,byte,i.hint):byteField(label,1,x,y,byte,i.max,i.hint);
      if (i.byte==&DivInstrumentFM::Operator::tl) f.color=arcColors.yellow;
      fields.push_back(f);
    }
    y++;
  }
  return fields;
}

// Which sample it plays, or for a drum kit, which sample on each note.
void FurnaceGUI::arcAddSampleInstrumentFields(std::vector<ArcField>& fields, DivInstrument* ins) {
  DivInstrumentAmiga& sampled=ins->amiga;
  const int lastSample=(int)e->song.sample.size()-1;
  const auto sampleText=[this,lastSample](int which) {
    if (which<0 || which>lastSample) return String("--");
    return arcHexOr(which,"")+" "+e->song.sample[which]->name.substr(0,16);
  };

  fields.push_back(arcNumberField("SAMPLE MAP",1,12,6,sampled.useNoteMap?"ON":"OFF",sampled.useNoteMap,0,1,1,"ON: ANOTHER SAMPLE ON EVERY NOTE",[&sampled](int value) {
    sampled.useNoteMap=value;
  }));
  if (!sampled.useNoteMap) {
    fields.push_back(arcNumberField("SAMPLE",1,9,8,sampleText(sampled.initSample),sampled.initSample,-1,lastSample,16,"HOLD B: CHOOSE   B: LISTEN",[&sampled](int value) {
      sampled.initSample=value;
    }));
    return;
  }

  ArcField octave=arcNumberField("OCTAVE",1,9,8,fmt::sprintf("%d",arcKitOctave),arcKitOctave,0,9,1,"HOLD B: SHOW ANOTHER OCTAVE",[this](int value) {
    arcKitOctave=value;
  });
  octave.inSong=false;
  fields.push_back(octave);
  for (int i=0; i<12; i++) {
    const int note=kitLowestNote+arcKitOctave*12+i;
    DivInstrumentAmiga::SampleMap& key=sampled.noteMap[note];
    const auto listen=[this,note]() {
      arcPlayNote(curIns,note);
    };
    ArcField which=arcNumberField(noteName(note),1,6,kitTop+i,sampleText(key.map),key.map,-1,lastSample,16,"HOLD B: CHOOSE   B: LISTEN",[&key](int value) {
      if (key.map<0) key.freq=arcAuditionNote; // a new sound starts at its own speed, whatever the note
      key.map=value;
    });
    which.press=listen;
    fields.push_back(which);
    if (key.map<0) continue;

    ArcField pitch=arcNumberField("AT",27,30,kitTop+i,noteName(key.freq),key.freq,0,arcNoteCount-1,12,"HOLD B: PITCH, C-4 IS NORMAL SPEED",[&key](int value) {
      key.freq=value;
    });
    pitch.press=listen;
    fields.push_back(pitch);
  }
}

// Two lines in the middle of a page that has nothing else to show.
static void drawNote(const ArcCanvas& c, const char* first, const char* second) {
  const char* const lines[]={first,second};
  for (int i=0; i<2; i++) {
    c.text(sideStripX*cell/2-(int)strlen(lines[i])*cell/2,(15+2*i)*cell,lines[i],arcColors.text);
  }
}

// What a sample instrument plays, below its settings. For a drum kit, that's the note
// under the cursor, or else the first one with a sound.
void FurnaceGUI::arcDrawInstrumentSample(const ArcCanvas& c, DivInstrument* ins, const ArcField* current) {
  int which=ins->amiga.initSample, top=kitTop;
  if (ins->amiga.useNoteMap) {
    const DivInstrumentAmiga::SampleMap* keys=&ins->amiga.noteMap[kitLowestNote+arcKitOctave*12];
    int key=(current==NULL)?-1:(current->y-kitTop);
    if (key<0 || key>=12) {
      key=0;
      while (key<11 && keys[key].map<0) key++;
    }
    which=keys[key].map;
    top=kitTop+13;
  }
  const DivSample* sample=(which>=0 && which<(int)e->song.sample.size())?e->song.sample[which]:NULL;
  arcDrawSampleShape(c,sample,top,0,sample==NULL?0:(int)sample->samples);
}

// Furnace draws these with its own colors: lend it the page's.
void FurnaceGUI::drawArcFMPictures(const ArcCanvas& c, const DivInstrument* ins, int envelopeY) {
  const std::pair<FurnaceGUIColors,ImU32> colors[]={
    {GUI_COLOR_FM_ALG_BG,arcColors.panel}, {GUI_COLOR_FM_ALG_LINE,arcColors.dim},
    {GUI_COLOR_FM_MOD,arcColors.cyan}, {GUI_COLOR_FM_CAR,arcColors.pink},
    {GUI_COLOR_FM_ENVELOPE,arcColors.cyan}, {GUI_COLOR_FM_ENVELOPE_RELEASE,arcColors.dim},
    {GUI_COLOR_FM_ENVELOPE_SUS_GUIDE,arcColors.block}
  };
  std::vector<ImVec4> furnaceColors;
  for (const auto& i: colors) {
    furnaceColors.push_back(uiColors[i.first]);
    uiColors[i.first]=ImGui::ColorConvertU32ToFloat4(i.second);
  }
  ImGui::PushStyleColor(ImGuiCol_FrameBg,arcColors.shade);
  ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding,0.0f);

  ImGui::SetCursorScreenPos(c.at(cell,7*cell+4));
  drawAlgorithm(ins->fm.alg,FM_ALGS_4OP,ImVec2(pageWidth*cell*c.scale,4*cell*c.scale));
  for (int i=0; i<4; i++) {
    const DivInstrumentFM::Operator& op=ins->fm.op[opOrder[i]];
    ImGui::SetCursorScreenPos(c.at((operatorX+i*operatorWidth)*cell-4,envelopeY));
    ImGui::PushID(i);
    drawFMEnv(op.tl,op.ar,op.dr,op.d2r,op.rr,op.sl,0,0,0,127,31,15,ImVec2((operatorWidth*cell-4)*c.scale,(pageBottom-envelopeY)*c.scale),ins->type);
    ImGui::PopID();
  }

  ImGui::PopStyleVar();
  ImGui::PopStyleColor();
  for (size_t i=0; i<furnaceColors.size(); i++) uiColors[colors[i].first]=furnaceColors[i];
}

// The fields, and a picture of the sound: algorithm and envelopes, or the sample.
void FurnaceGUI::drawArcInstr(const ArcCanvas& c) {
  std::vector<ArcField> fields=arcInstrFields();
  DivInstrument* ins=arcInstrument();
  drawArcTitle(c,"INSTR",ins==NULL?"--":arcHexOr(curIns,""),ins==NULL?"NO INSTRUMENTS YET":ins->name);
  if (ins==NULL) {
    drawArcFields(c,fields);
    return;
  }

  if (isFourOperatorFM(ins)) {
    const int envelopeY=(operatorTop+1+operatorSettingCount)*cell+2;
    drawArcFMPictures(c,ins,envelopeY);
    // the same shade as behind the envelope drawings: these make them
    c.box(pageX*cell-3,(operatorTop+1+envelopeFirst)*cell-1,pageWidth*cell+3,(envelopeLast-envelopeFirst+1)*cell+1,arcColors.shade);
    for (int i=0; i<4; i++) {
      // same colors as the drawing: pink ones are heard, cyan ones shape them
      c.text((operatorX+i*operatorWidth)*cell,operatorTop*cell,fmt::sprintf("OP%d",i+1).c_str(),isCarrier(ins->fm.alg&7,i)?arcColors.pink:arcColors.cyan);
    }
  } else if (isSampleInstrument(ins)) {
    if (e->song.sample.empty() && !ins->amiga.useNoteMap) {
      drawNote(c,"NO SAMPLES YET: ADD ONE ON THE","SAMPLE PAGE, HOLD C + DOWN");
    } else {
      arcDrawInstrumentSample(c,ins,arcCurrentField(fields));
    }
  } else if (isWaveInstrument(ins) && e->song.wave.empty()) {
    drawNote(c,"NO WAVES YET: MAKE ONE ON THE","WAVE PAGE: C + DOWN, C + RIGHT");
  } else {
    drawNote(c,"THIS SOUND IS SHAPED ON THE","MACRO PAGE: HOLD C + RIGHT");
  }
  drawArcFields(c,fields);
}

// --- MACRO ------------------------------------------------------------------------

static const int macroTop=listTop, macroX=5;
static const int macroMostSteps=255;
static const int macroNone=255; // where the loop or the release is when there is none
static const int fixedNote=1<<30; // marks an arpeggio step as a note, not a distance

struct MacroColumn {
  const char* label;
  DivInstrumentMacro* macro;
  int min, max, bigStep;
  const char* hint;
};

// How far a volume macro goes up depends on the chip.
static int loudestVolume(const DivInstrument* ins) {
  switch (ins->type) {
    case DIV_INS_FM: return 127;
    case DIV_INS_AMIGA: return 64;
    case DIV_INS_FDS: return 32;
    case DIV_INS_PCE: return 31;
    default: return 15;
  }
}

// The macros that matter for this type of instrument. Furnace has more.
static std::vector<MacroColumn> macroColumns(DivInstrument* ins, int waveCount) {
  const bool isFM=isFourOperatorFM(ins);
  std::vector<MacroColumn> columns;
  const int maxVolume=loudestVolume(ins);
  columns.push_back({"VOL",&ins->std.volMacro,0,maxVolume,isFM?16:4,"VOLUME"});
  columns.push_back({"ARP",&ins->std.arpMacro,-120,120,12,"NOTES UP OR DOWN, IN SEMITONES"});
  columns.push_back({"PIT",&ins->std.pitchMacro,-2048,2047,16,"PITCH, IN TINY STEPS (ARP: NOTES)"});
  if (ins->type==DIV_INS_STD) {
    columns.push_back({"NOI",&ins->std.dutyMacro,0,3,1,"NOISE: 1 NOISE, 0 BUZZ"});
  }
  if (isWaveInstrument(ins)) {
    columns.push_back({"WAV",&ins->std.waveMacro,0,MAX(0,waveCount-1),16,"WHICH WAVE"});
  }
  return columns;
}

// Furnace can also make a macro from an envelope or an LFO instead of steps.
static bool hasSteps(const DivInstrumentMacro* macro) {
  return (macro->open&6)==0;
}

// In an arpeggio, a step can be a note of its own. Furnace marks those by one bit that
// differs from the one above it, which also works for negative numbers.
static bool isFixedNote(const MacroColumn& column, int value) {
  return column.min==-120 && ((value^(value>>1))&fixedNote);
}

// A step as text; "=" is in front of a fixed note.
static String macroStepText(const MacroColumn& column, int value) {
  if (isFixedNote(column,value)) return fmt::sprintf("=%d",value^fixedNote);
  return fmt::sprintf("%d",value);
}

// A column per macro, a row per step. The font's @ is an arrow: it
// marks where the loop starts.
void FurnaceGUI::drawArcMacro(const ArcCanvas& c) {
  DivInstrument* ins=arcInstrument();
  drawArcTitle(c,"MACRO",ins==NULL?"--":arcHexOr(curIns,""),ins==NULL?"":ins->name);
  if (ins==NULL) {
    drawArcHint(c,"MAKE AN INSTRUMENT: HOLD C + LEFT");
    return;
  }

  const std::vector<MacroColumn> columns=macroColumns(ins,(int)e->song.wave.size());
  arcMacroColumn=arcClamp(arcMacroColumn,(int)columns.size()-1);
  const int firstRow=arcFirstRowShown(arcMacroRow,macroMostSteps);

  const int macroWidth=(sideStripX-macroX)/(int)columns.size();
  for (int line=0; line<listRows; line++) arcDrawRowNumber(c,line,firstRow+line,4);
  for (size_t i=0; i<columns.size(); i++) {
    const DivInstrumentMacro* macro=columns[i].macro;
    const int x=(macroX+(int)i*macroWidth)*cell;
    c.text(x,2*cell,columns[i].label,arcColors.cyan);
    if (i%2==0) c.box(x-3,macroTop*cell-4,macroWidth*cell-2,listRows*cell+4,arcColors.shade);
    for (int line=0; line<listRows; line++) {
      const int row=firstRow+line, y=(macroTop+line)*cell;
      const bool filled=hasSteps(macro) && row<macro->len;
      const bool selected=((int)i==arcMacroColumn && row==arcMacroRow);
      const String shown=filled?macroStepText(columns[i],macro->val[row]):(hasSteps(macro)?"--":"AUTO");
      c.value(x,y,shown.c_str(),filled?arcColors.text:arcColors.dim,selected);
      if (filled && row==macro->loop) c.text(x+5*cell+2,y,"@",arcColors.green);
    }
  }

  const DivInstrumentMacro* macro=columns[arcMacroColumn].macro;
  if (!hasSteps(macro)) {
    drawArcHint(c,"MADE FROM AN ENVELOPE OR LFO");
  } else if (arcMacroRow>=macro->len) {
    drawArcHint(c,String(columns[arcMacroColumn].hint)+"   B: ADD STEPS");
  } else {
    drawArcHint(c,"HOLD B, TAP C: END HERE  B,B: LOOP");
  }
}

// The column is limited where it's drawn: how many there are depends on the type.
void FurnaceGUI::arcMoveMacro(int x, int y) {
  arcMacroColumn=MAX(0,arcMacroColumn+x);
  arcMacroRow=arcClamp(arcMacroRow+y,macroMostSteps-1);
}

// The one under the cursor, or NULL if it isn't made of steps.
DivInstrumentMacro* FurnaceGUI::arcCurrentMacro() {
  DivInstrument* ins=arcInstrument();
  if (ins==NULL) return NULL;
  const std::vector<MacroColumn> columns=macroColumns(ins,(int)e->song.wave.size());
  DivInstrumentMacro* macro=columns[arcClamp(arcMacroColumn,(int)columns.size()-1)].macro;
  return hasSteps(macro)?macro:NULL;
}

// B past the end: steps up to here. B twice on a step: the loop starts there.
void FurnaceGUI::arcTapMacro() {
  DivInstrumentMacro* macro=arcCurrentMacro();
  if (macro==NULL) return;
  const bool doubleTap=arcIsDoubleTap();
  const int row=arcMacroRow;

  if (row>=macro->len) {
    // a new volume macro starts at full volume: at 0 there's nothing to hear
    const MacroColumn volume=macroColumns(arcInstrument(),(int)e->song.wave.size())[0];
    const int first=(macro==volume.macro)?volume.max:0;
    e->lockEngine([macro,row,first]() {
      const int last=(macro->len>0)?macro->val[macro->len-1]:first;
      for (int i=macro->len; i<=row; i++) macro->val[i]=last;
      macro->len=row+1;
    });
    arcInstrumentChanged();
  } else if (doubleTap) {
    macro->loop=(macro->loop==row)?macroNone:row;
    arcInstrumentChanged();
  }
  arcPlayNote(curIns,arcAuditionNote);
}

// B + D-pad on a step.
void FurnaceGUI::arcChangeMacro(int small, int big) {
  DivInstrumentMacro* macro=arcCurrentMacro();
  if (macro==NULL || arcMacroRow>=macro->len) return;
  const std::vector<MacroColumn> columns=macroColumns(arcInstrument(),(int)e->song.wave.size());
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
    if (macro->loop>=row) macro->loop=macroNone;
    if (macro->rel>=row) macro->rel=macroNone;
  });
  arcInstrumentChanged();
}

// --- PROJECT ----------------------------------------------------------------------

// The song's name, speed and size.
std::vector<ArcField> FurnaceGUI::arcProjectFields() {
  std::vector<ArcField> fields;
  DivSubSong* sub=e->curSubSong;
  int y=5; // in the middle, with SPEED 2 or without

  const auto addName=[&](const char* label, String& text) {
    fields.push_back(arcNameField(label,1,13,y,text));
    y+=2;
  };
  const auto addNumber=[&](const char* label, int value, int min, int max, int bigStep, const char* hint, const std::function<void(int)>& set) {
    fields.push_back(arcNumberField(label,1,13,y,fmt::sprintf("%d",value),value,min,max,bigStep,hint,[this,set](int changed) {
      e->lockEngine([set,changed]() {
        set(changed);
      });
      recalcTimestamps=true;
    }));
    y+=2;
  };

  addName("SONG",e->song.name);
  addName("AUTHOR",e->song.author);
  y+=2;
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
  y+=2;
  addNumber("ROWS",sub->patLen,1,DIV_MAX_PATTERNS,16,"ROWS IN EVERY PATTERN",[sub](int value) {
    sub->patLen=value;
  });
  addNumber("BEAT",sub->hilightA,1,64,4,"ROWS IN A BEAT",[sub](int value) {
    sub->hilightA=value;
  });
  return fields;
}

// Nothing but its fields.
void FurnaceGUI::drawArcProject(const ArcCanvas& c) {
  std::vector<ArcField> fields=arcProjectFields();
  drawArcTitle(c,"PROJECT","","");
  drawArcFields(c,fields);
}
