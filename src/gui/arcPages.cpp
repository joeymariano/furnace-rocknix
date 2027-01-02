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
ArcField arcNumberField(const char* label, const ArcPlace& at, const String& shown,
  const ArcRange& range, const char* hint, const ArcSetter& set) {
  ArcField f;
  f.label=label;
  f.labelX=at.labelX;
  f.x=at.x;
  f.y=at.y;
  f.shown=shown;
  f.value=range.value;
  f.min=range.min;
  f.max=range.max;
  f.bigStep=range.bigStep;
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
ArcField arcNameField(const char* label, const ArcPlace& at, String& text) {
  ArcField f;
  f.label=label;
  f.labelX=at.labelX;
  f.x=at.x;
  f.y=at.y;
  f.text=&text;
  f.hint="HOLD B: LETTERS  HOLD B, TAP C: DELETE";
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

// A name, with marked letters shaded and the one under the cursor in a block. While it's
// empty, the placeholder stands there.
void FurnaceGUI::drawArcName(const ArcCanvas& c, int x, int y, const String& text, const char* placeholder, ImU32 color, bool selected) {
  const String shown=text.empty()?String(placeholder):text;
  for (int i=0; selected && i<(int)shown.size(); i++) {
    if (arcInBlock(i,arcBlockRow)) c.box(x+i*cell,y-1,cell,cell+1,arcColors.block);
  }
  c.text(x,y,shown.c_str(),text.empty()?arcColors.dim:color);
  if (!selected) return;
  // past the end it's a space
  const int letter=MIN(arcLetter,(int)text.size());
  c.value(x+letter*cell,y,letter<(int)shown.size()?shown.substr(letter,1).c_str():" ",color,true);
}

// Draws them all, and the hint of the one under the cursor.
void FurnaceGUI::drawArcFields(const ArcCanvas& c, std::vector<ArcField>& fields) {
  const ArcField* current=arcCurrentField(fields);
  for (const ArcField& i: fields) {
    const bool selected=(&i==current);
    c.text(i.labelX*cell,i.y*cell,i.label.c_str(),arcColors.dim);
    if (i.text!=NULL) {
      drawArcName(c,i.x*cell,i.y*cell,*i.text,"--------",i.color,selected);
    } else {
      c.value(i.x*cell,i.y*cell,i.shown.c_str(),i.color,selected); // a value or a button
    }
  }
  if (current!=NULL) arcSetHint(current->hint);
}

// The closest field in that direction; rows count more than columns.
void FurnaceGUI::arcMoveField(int x, int y) {
  std::vector<ArcField> fields=arcFields();
  const ArcField* from=arcCurrentField(fields);
  if (from==NULL) return;

  int best=-1, bestDistance=0;
  for (size_t i=0; i<fields.size(); i++) {
    const int across=fields[i].x-from->x, down=fields[i].y-from->y;
    // left and right stay on the same row
    const bool ahead=(x!=0)?(down==0 && across*x>0):(down*y>0);
    if (!ahead) continue;
    const int distance=abs(down)*gridCols+abs(across);
    if (best<0 || distance<bestDistance) {
      best=i;
      bestDistance=distance;
    }
  }
  if (best>=0) arcFieldAt[arcPage]=best;
  // a name starts at its first letter
  arcLetter=0;
}

// The name under the cursor, on any page that has one. NULL if it's on something else.
String* FurnaceGUI::arcEditedText() {
  if (arcPage==ARC_PAGE_FILES) return arcFilesMenu?NULL:arcTypedName();
  std::vector<ArcField> fields=arcFields();
  const ArcField* current=arcCurrentField(fields);
  return (current==NULL)?NULL:current->text;
}

// No invisible spaces at the end of a name.
static void dropLastSpaces(String& text) {
  while (!text.empty() && text.back()==' ') text.pop_back();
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
  dropLastSpaces(text);
}

// B + C on a name: the letter under the cursor goes, or all marked ones, and the rest
// closes up. Behind the last letter, that one goes: tapping on empties the name.
void FurnaceGUI::arcDeleteText() {
  String* text=arcEditedText();
  if (text==NULL || text->empty()) return;
  const ArcRect marked=arcMarked(); // without a block, just the cursor
  const int last=(int)text->size()-1;
  const int from=arcClamp(marked.left,last), to=arcClamp(marked.right,last);
  text->erase(from,to-from+1);
  dropLastSpaces(*text);

  arcLetter=MIN(from,(int)text->size());
  arcBlock=false;
  arcClearMessage();
  if (arcPage!=ARC_PAGE_FILES) arcFieldChanged(); // a file's name isn't in the song
}

// B + D-pad: small is left/right, big is up/down.
void FurnaceGUI::arcChangeField(int small, int big) {
  std::vector<ArcField> fields=arcFields();
  ArcField* field=arcCurrentField(fields);
  if (field==NULL) return;
  if (field->text!=NULL) {
    arcChangeText(*field->text,small,big);
  } else if (field->set) {
    // stop at the lowest and highest
    const int value=field->value+small*field->step+big*field->bigStep;
    field->set(MAX(field->min,MIN(value,field->max)));
  } else {
    return;
  }
  if (field->inSong) arcFieldChanged();
}

// After changing something in the song. An instrument also needs an undo step, and the
// chips have to know.
void FurnaceGUI::arcFieldChanged() {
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
    arcPlayInstrument();
  } else if (arcPage==ARC_PAGE_SAMPLE) {
    arcPlaySample();
  } else if (arcPage==ARC_PAGE_WAVE) {
    arcPlayWave();
  }
}

// --- INSTR ------------------------------------------------------------------------

// Our own names for what the Genesis has, Furnace's for the rest.
static String typeName(DivInstrumentType type) {
  switch (type) {
    case DIV_INS_FM: return "FM";
    case DIV_INS_STD: return "PSG";
    case DIV_INS_AMIGA: return "SAMPLE";
    default: return (type<DIV_INS_MAX)?arcUpperCase(insTypes[type][0]).substr(0,12):"?";
  }
}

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

static const int noiseEveryPitch=3; // a step of NOI: see psgNoises

// One of the type that fits the cursor's channel. False if there's no room for it.
bool FurnaceGUI::arcNewInstrument() {
  const int created=e->addInstrument(cursor.xCoarse);
  if (created<0) {
    arcSay("TOO MANY INSTRUMENTS");
    return false;
  }
  // the NES's sample channel: with Furnace's own choice, notes are 16 speeds, not pitches
  const int chan=cursor.xCoarse;
  const bool samplesOnly=(e->getChannelType(chan)==DIV_CH_PCM && e->getPreferInsSecondType(chan)==DIV_INS_AMIGA);
  if (samplesOnly) {
    DivInstrument* ins=e->song.ins[created];
    ins->type=DIV_INS_AMIGA;
    if (!e->song.sample.empty()) ins->amiga.initSample=0;
  }
  // the PSG keeps the noise of whatever sounded before, so a noise instrument has to say
  // which one it wants, or it keeps changing (Joey, 2027-01-01)
  if (arcIsPSGNoise(chan)) {
    DivInstrumentMacro& noise=e->song.ins[created]->std.dutyMacro;
    noise.val[0]=noiseEveryPitch;
    noise.len=1;
  }
  // show it
  setCurIns(created);
  MARK_MODIFIED
  arcSay("NEW "+typeName(e->song.ins[created]->type)+" INSTRUMENT "+arcHexOr(created,""));
  return true;
}

// A field for one byte of an instrument. Some of them count backwards in the chip, as how
// much quieter it gets: those are turned around here, so that 0 is always the least (Joey,
// 2026-12-29). The song keeps the chip's number.
static ArcField byteField(const char* label, const ArcPlace& at, unsigned char& byte, int max, const char* hint, bool isBackwards=false) {
  unsigned char* target=&byte;
  const int shown=isBackwards?arcClamp(max-byte,max):byte;
  return arcNumberField(label,at,arcHexOr(shown,""),{shown,0,max,(max>31)?16:4},hint,[target,max,isBackwards](int value) {
    *target=isBackwards?(max-value):value;
  });
}

// The SSG envelope is one of eight shapes, 08 to 0F. Everything below 08 is off, so
// that's one step here.
static ArcField ssgField(const char* label, const ArcPlace& at, unsigned char& byte, const char* hint) {
  static const int firstShape=8;
  unsigned char* target=&byte;
  const bool on=(byte>=firstShape);
  const int choice=on?(byte-firstShape+1):0; // 0 is off
  return arcNumberField(label,at,on?arcHexOr(byte,""):"--",{choice,0,8,4},hint,[target](int value) {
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
  bool isBackwards=false; // in the chip, 0 is the most
};
static const OperatorSetting operatorSettings[]={
  {"TL", &DivInstrumentFM::Operator::tl, 127, "LEVEL: 00 IS SILENT, 7F LOUDEST", true},
  {"MUL", &DivInstrumentFM::Operator::mult, 15, "MULTIPLY THE PITCH"},
  {"DT", &DivInstrumentFM::Operator::dt, 6, "DETUNE: 03 IS NONE"}, // 07 is none again
  {"AR", &DivInstrumentFM::Operator::ar, 31, "ATTACK: HIGHER IS FASTER"},
  {"DR", &DivInstrumentFM::Operator::dr, 31, "DECAY: HIGHER IS FASTER"},
  {"SL", &DivInstrumentFM::Operator::sl, 15, "SUSTAIN: 00 IS SILENT, 0F LOUDEST", true},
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

// FM, PSG or sample: whatever the song's chips can play. The settings of the
// other types stay in the instrument, so switching back loses nothing.
ArcField FurnaceGUI::arcInstrTypeField(DivInstrument* ins) {
  const std::vector<DivInstrumentType> types=e->getPossibleInsTypes();
  const int current=std::find(types.begin(),types.end(),ins->type)-types.begin();

  // which channels can play it, for the hint
  String channels;
  for (int i=0; i<e->song.chans; i++) {
    if (e->getPreferInsType(i)!=ins->type && e->getPreferInsSecondType(i)!=ins->type) continue;
    channels+=" "+arcChannelLabel(i);
  }
  const String hint="HOLD B: TYPE  ON"+(channels.empty()?" NO CHANNEL":channels);

  const int last=(int)types.size()-1;
  ArcField field=arcNumberField("",{1,1,4},typeName(ins->type),{current,0,last,1},hint.c_str(),[this,ins,types](int value) {
    ins->type=types[value];
    // so that there's something to hear right away
    if (isSampleInstrument(ins) && ins->amiga.initSample<0 && !e->song.sample.empty()) ins->amiga.initSample=0;
  });
  field.color=arcColors.purple;
  return field;
}

// What all instruments have: number, name, type and files. Then what this type has.
std::vector<ArcField> FurnaceGUI::arcInstrFields() {
  std::vector<ArcField> fields;
  const ArcField add=arcButtonField("NEW",14,4,"B: NEW INSTRUMENT FOR THIS CHANNEL",[this]() {
    arcNewInstrument();
  });

  // without any instruments, making one is all there is to do
  DivInstrument* ins=arcInstrument();
  if (ins==NULL) {
    fields.push_back(add);
    return fields;
  }

  // which one
  const ArcRange numbers={curIns,0,(int)e->song.ins.size()-1,16};
  ArcField number=arcNumberField("INST",{1,6,2},arcHexOr(curIns,""),numbers,chooseHint,[this](int value) {
    setCurIns(value);
  });
  number.color=arcColors.cyan;
  number.inSong=false; // looking at another one changes nothing
  fields.push_back(number);
  fields.push_back(arcNameField("",{9,9,2},ins->name));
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

  // What this type has. Types that aren't here are shaped on MACRO only.
  if (isSampleInstrument(ins)) arcAddSampleInstrumentFields(fields,ins);
  if (isWaveInstrument(ins)) arcAddWaveInstrumentField(fields,ins);
  if (ins->type==DIV_INS_GB) arcAddGameBoyFields(fields,ins);
  if (isFourOperatorFM(ins)) arcAddFMFields(fields,ins);
  return fields;
}

// The FM voice: what all four operators share, then a table with a column for each.
void FurnaceGUI::arcAddFMFields(std::vector<ArcField>& fields, DivInstrument* ins) {
  DivInstrumentFM& fm=ins->fm;
  fields.push_back(byteField("ALG",{1,5,6},fm.alg,7,"ALGORITHM: HOW THE 4 CONNECT"));
  fields.push_back(byteField("FB",{10,13,6},fm.fb,7,"FEEDBACK OF OPERATOR 1"));
  fields.push_back(byteField("FMS",{18,22,6},fm.fms,7,"LFO CHANGES THE PITCH"));
  fields.push_back(byteField("AMS",{27,31,6},fm.ams,3,"LFO CHANGES THE LEVEL"));

  int y=operatorTop+1; // below the headings OP1 to OP4
  for (const OperatorSetting& i: operatorSettings) {
    for (int op=0; op<4; op++) {
      // Furnace keeps the operators in the chip's order: 1, 3, 2, 4
      unsigned char& byte=fm.op[opOrder[op]].*(i.byte);
      const char* label=(op==0)?i.label:""; // once per row
      const ArcPlace at={1,operatorX+op*operatorWidth,y};
      // the SSG envelope can be off, which a plain number can't show
      const bool isSSG=(i.byte==&DivInstrumentFM::Operator::ssgEnv);
      ArcField field=isSSG?ssgField(label,at,byte,i.hint):byteField(label,at,byte,i.max,i.hint,i.isBackwards);
      // the level is changed the most: easy to find
      if (i.byte==&DivInstrumentFM::Operator::tl) field.color=arcColors.yellow;
      fields.push_back(field);
    }
    y++;
  }
}

// Which wave it plays. Furnace keeps that as the first step of the wave macro.
void FurnaceGUI::arcAddWaveInstrumentField(std::vector<ArcField>& fields, DivInstrument* ins) {
  DivInstrumentMacro& waves=ins->std.waveMacro;
  const bool noWaves=e->song.wave.empty();
  const int wave=(waves.len>0)?waves.val[0]:0;
  const int last=MAX(0,(int)e->song.wave.size()-1);
  const char* hint=noWaves?"MAKE A WAVE FIRST: C + DOWN, C + RIGHT":chooseHint;
  fields.push_back(arcNumberField("WAVE",{1,9,6},noWaves?"--":arcHexOr(wave,""),{wave,0,last,16},hint,[&waves](int value) {
    if (waves.len==0) waves.len=1;
    waves.val[0]=value;
  }));
}

// Which sample it plays, or for a drum kit, which sample on each note.
void FurnaceGUI::arcAddSampleInstrumentFields(std::vector<ArcField>& fields, DivInstrument* ins) {
  DivInstrumentAmiga& sampled=ins->amiga;
  const int lastSample=(int)e->song.sample.size()-1;
  const auto sampleText=[this,lastSample](int which) {
    if (which<0 || which>lastSample) return String("--");
    return arcHexOr(which,"")+" "+e->song.sample[which]->name.substr(0,16);
  };

  const bool isKit=sampled.useNoteMap;
  fields.push_back(arcNumberField("SAMPLE MAP",{1,12,6},isKit?"ON":"OFF",{isKit,0,1,1},
    "ON: ANOTHER SAMPLE ON EVERY NOTE",[&sampled](int value) {
    sampled.useNoteMap=value;
  }));

  // one sample for all notes
  if (!isKit) {
    const ArcRange samples={sampled.initSample,-1,lastSample,16};
    fields.push_back(arcNumberField("SAMPLE",{1,9,8},sampleText(sampled.initSample),samples,chooseHint,[&sampled](int value) {
      sampled.initSample=value;
    }));
    return;
  }

  // a drum kit: which octave of it is on screen
  const String octaveText=fmt::sprintf("%d",arcKitOctave);
  ArcField octave=arcNumberField("OCTAVE",{1,9,8},octaveText,{arcKitOctave,0,9,1},
    "HOLD B: SHOW ANOTHER OCTAVE",[this](int value) {
    arcKitOctave=value;
  });
  octave.inSong=false; // only what's shown
  fields.push_back(octave);
  // a row per note: its sample, and the pitch to play it at
  for (int i=0; i<12; i++) {
    const int note=kitLowestNote+arcKitOctave*12+i;
    DivInstrumentAmiga::SampleMap& key=sampled.noteMap[note];
    const auto listen=[this,note]() {
      arcPlayNote(curIns,note,cursor.xCoarse);
    };
    const ArcRange samples={key.map,-1,lastSample,16};
    ArcField which=arcNumberField(noteName(note),{1,6,kitTop+i},sampleText(key.map),samples,chooseHint,[&key](int value) {
      if (key.map<0) key.freq=arcAuditionNote; // a new sound starts at its own speed, whatever the note
      key.map=value;
    });
    which.press=listen;
    fields.push_back(which);
    if (key.map<0) continue; // no sample, no pitch

    const ArcRange pitches={key.freq,0,arcNoteCount-1,12};
    ArcField pitch=arcNumberField("AT",{27,30,kitTop+i},noteName(key.freq),pitches,
      "HOLD B: PITCH, C-4 IS NORMAL SPEED",[&key](int value) {
      key.freq=value;
    });
    pitch.press=listen;
    fields.push_back(pitch);
  }
}

// --- INSTR: the Game Boy's envelope ---

static const int gbTop=9, gbValueX=12, gbPictureTop=20; // in characters
static const int gbEndless=64; // one more than the longest sound
static const int gbSlowestFade=7;

// How the volume goes: made by the chip (START, FADE, LENGTH), or step by step on MACRO.
void FurnaceGUI::arcAddGameBoyFields(std::vector<ArcField>& fields, DivInstrument* ins) {
  DivInstrumentGB& gb=ins->gb;
  int y=gbTop; // moved down by every field
  const auto add=[&](const char* label, const String& shown, const ArcRange& range, const char* hint, const ArcSetter& set) {
    fields.push_back(arcNumberField(label,{1,gbValueX,y},shown,range,hint,set));
    y+=2;
  };

  add("VOLUME BY",gb.softEnv?"MACRO":"ENVELOPE",{gb.softEnv,0,1,1},"MACRO: STEP BY STEP, HOLD C + RIGHT",[&gb](int value) {
    gb.softEnv=value;
  });
  if (gb.softEnv) return; // the rest is the chip's own envelope, which MACRO replaces

  add("START",fmt::sprintf("%d",gb.envVol),{gb.envVol,0,15,4},"HOW LOUD IT STARTS",[&gb](int value) {
    gb.envVol=value;
  });
  // the chip counts how long a step takes; here it's how fast it goes, from none up
  const auto turnAround=[](int fade) {
    return (fade==0)?0:(gbSlowestFade+1-fade);
  };
  const int fade=turnAround(gb.envLen);
  add("FADE",fade==0?"NONE":fmt::sprintf("%d",fade),{fade,0,gbSlowestFade,1},"HIGHER IS FASTER",[&gb,turnAround](int value) {
    gb.envLen=turnAround(value);
  });
  add("GOES",gb.envDir?"UP":"DOWN",{gb.envDir,0,1,1},"FADE OUT, OR GET LOUDER",[&gb](int value) {
    gb.envDir=value;
  });
  const int length=gb.soundLenInfinite?gbEndless:(gb.soundLen&(gbEndless-1));
  const String lengthText=gb.soundLenInfinite?"ENDLESS":fmt::sprintf("%d",length);
  add("LENGTH",lengthText,{length,0,gbEndless,16},"CUTS IT SHORT: 1 IS THE SHORTEST",[&gb](int value) {
    gb.soundLenInfinite=(value==gbEndless);
    gb.soundLen=gb.soundLenInfinite?255:MAX(1,value); // Furnace warns about 0: it can stick
  });
}

// The volume over time, as the chip makes it: a step of 15 every FADE/64 seconds, and
// silence after LENGTH/256 seconds.
static void drawGameBoyEnvelope(const ArcCanvas& c, const DivInstrumentGB& gb) {
  const int x=pageX*cell, y=gbPictureTop*cell, width=pageWidth*cell, height=pageBottom-y;
  const float secondsShown=1.75f; // the longest fade takes 1.64
  c.box(x,y,width,height,arcColors.panel);
  for (int i=0; i<width; i++) {
    const float seconds=secondsShown*i/width;
    if (!gb.soundLenInfinite && seconds>=(gb.soundLen&63)/256.0f) break;
    const int steps=(gb.envLen==0)?0:(int)(seconds*64.0f/gb.envLen);
    const int volume=arcClamp(gb.envVol+(gb.envDir?steps:-steps),15);
    const int level=1+volume*(height-1)/15;
    c.box(x+i,y+height-level,1,level,arcColors.green);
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
  // keep Furnace's, to put them back at the end
  std::vector<ImVec4> furnaceColors;
  for (const auto& i: colors) {
    furnaceColors.push_back(uiColors[i.first]);
    uiColors[i.first]=ImGui::ColorConvertU32ToFloat4(i.second);
  }
  ImGui::PushStyleColor(ImGuiCol_FrameBg,arcColors.shade);
  ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding,0.0f);

  // how the operators connect
  ImGui::SetCursorScreenPos(c.at(cell,7*cell+4));
  drawAlgorithm(ins->fm.alg,FM_ALGS_4OP,ImVec2(pageWidth*cell*c.scale,4*cell*c.scale));
  // the volume of each one over time
  for (int i=0; i<4; i++) {
    const DivInstrumentFM::Operator& op=ins->fm.op[opOrder[i]];
    ImGui::SetCursorScreenPos(c.at((operatorX+i*operatorWidth)*cell-4,envelopeY));
    ImGui::PushID(i);
    const ImVec2 size((operatorWidth*cell-4)*c.scale,(pageBottom-envelopeY)*c.scale);
    drawFMEnv(op.tl,op.ar,op.dr,op.d2r,op.rr,op.sl,0,0,0,127,31,15,size,ins->type);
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

  // what the page shows besides fields depends on the type
  if (isFourOperatorFM(ins)) {
    const int envelopeY=(operatorTop+1+operatorSettingCount)*cell+2;
    drawArcFMPictures(c,ins,envelopeY);
    // the same shade as behind the envelope drawings: these make them
    const int bandTop=(operatorTop+1+envelopeFirst)*cell, bandHeight=(envelopeLast-envelopeFirst+1)*cell;
    c.box(pageX*cell-3,bandTop-1,pageWidth*cell+3,bandHeight+1,arcColors.shade);
    for (int i=0; i<4; i++) {
      // same colors as the drawing: pink ones are heard, cyan ones shape them
      const ImU32 color=isCarrier(ins->fm.alg&7,i)?arcColors.pink:arcColors.cyan;
      c.text((operatorX+i*operatorWidth)*cell,operatorTop*cell,fmt::sprintf("OP%d",i+1).c_str(),color);
    }
  } else if (isSampleInstrument(ins)) {
    if (e->song.sample.empty() && !ins->amiga.useNoteMap) {
      drawNote(c,"NO SAMPLES YET: ADD ONE ON THE","SAMPLE PAGE, HOLD C + DOWN");
    } else {
      arcDrawInstrumentSample(c,ins,arcCurrentField(fields));
    }
  } else if (ins->type==DIV_INS_GB) {
    if (!ins->gb.softEnv) drawGameBoyEnvelope(c,ins->gb);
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
  const char* const* stepHints=NULL; // what each value means, where a number says too little
};

// The Genesis's PSG. 0 and 1 only listen to three notes; 2 and 3 have the whole range, but
// take over the pitch of the third square wave.
static const char* const psgNoises[]={
  "0: BUZZ, ONLY 3 PITCHES: C, C#, D",
  "1: NOISE, ONLY 3 PITCHES: C, C#, D",
  "2: BUZZ, EVERY PITCH. KEEP S3 SILENT",
  "3: NOISE, EVERY PITCH. KEEP S3 SILENT"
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
static std::vector<MacroColumn> macroColumns(DivInstrument* ins, const DivSong& song) {
  const bool isFM=isFourOperatorFM(ins);
  std::vector<MacroColumn> columns;
  const int maxVolume=loudestVolume(ins);
  // the Game Boy's own envelope would win
  const bool usesEnvelope=(ins->type==DIV_INS_GB && !ins->gb.softEnv);
  if (!usesEnvelope) columns.push_back({"VOL",&ins->std.volMacro,0,maxVolume,isFM?16:4,"VOLUME"});
  columns.push_back({"ARP",&ins->std.arpMacro,-120,120,12,"SEMITONES UP OR DOWN"});
  // in some songs from other trackers, it's in the chip's own steps
  const char* pitchHint=song.compatFlags.linearPitch?"PITCH: 128 IS ONE SEMITONE":"TINY STEPS OF PITCH";
  columns.push_back({"PIT",&ins->std.pitchMacro,-2048,2047,16,pitchHint});
  // Furnace calls it duty; what it does depends on the chip
  switch (ins->type) {
    case DIV_INS_STD:
      columns.push_back({"NOI",&ins->std.dutyMacro,0,3,1,"EMPTY: NOISE AS BEFORE",psgNoises});
      break;
    case DIV_INS_NES:
    case DIV_INS_GB:
      columns.push_back({"DUT",&ins->std.dutyMacro,0,3,1,"PULSE WIDTH, OR 1: BUZZ"});
      break;
    case DIV_INS_VBOY:
      columns.push_back({"NOI",&ins->std.dutyMacro,0,7,1,"NOISE: 8 DIFFERENT ONES"});
      break;
    default:
      break;
  }
  if (isWaveInstrument(ins)) {
    columns.push_back({"WAV",&ins->std.waveMacro,0,MAX(0,(int)song.wave.size()-1),16,"WHICH WAVE"});
  }
  return columns;
}

// Furnace can also make a macro from an envelope or an LFO instead of steps.
static bool hasSteps(const DivInstrumentMacro* macro) {
  return (macro->open&6)==0;
}

// Only an arpeggio goes this low.
static bool isArpeggio(const MacroColumn& column) {
  return column.min==-120;
}

// In an arpeggio, a step can be a note of its own. Furnace marks those by one bit that
// differs from the one above it, which also works for negative numbers.
static bool isFixedNote(const MacroColumn& column, int value) {
  return isArpeggio(column) && ((value^(value>>1))&fixedNote);
}

// A step as text; "=" is in front of a fixed note.
static String macroStepText(const MacroColumn& column, int value) {
  if (isFixedNote(column,value)) return fmt::sprintf("=%d",value^fixedNote);
  return fmt::sprintf("%d",value);
}

// The bottom line: what this step means, if its number doesn't say enough, and what B does.
static String macroHint(const MacroColumn& column, int row) {
  const DivInstrumentMacro* macro=column.macro;
  if (!hasSteps(macro)) return "MADE FROM AN ENVELOPE OR LFO";
  if (row>=macro->len) return String(column.hint)+"   B: ADD STEPS";

  String hint;
  const int step=macro->val[row];
  if (column.stepHints!=NULL && step>=column.min && step<=column.max) hint=String(column.stepHints[step-column.min])+"   ";
  hint+=(row==macro->len-1)?"B,B: LOOP ALL   HOLD B, TAP C: REMOVE":"B,B: LOOP HERE   HOLD B, TAP C: END";
  return hint;
}

// A column per macro, a row per step. The font's @ is an arrow: it
// marks where the loop starts.
void FurnaceGUI::drawArcMacro(const ArcCanvas& c) {
  DivInstrument* ins=arcInstrument();
  drawArcTitle(c,"MACRO",ins==NULL?"--":arcHexOr(curIns,""),ins==NULL?"":ins->name);
  if (ins==NULL) {
    arcSetHint("MAKE AN INSTRUMENT: HOLD C + LEFT");
    return;
  }

  // which macros there are depends on the type of the instrument
  const std::vector<MacroColumn> columns=macroColumns(ins,e->song);
  arcMacroColumn=arcClamp(arcMacroColumn,(int)columns.size()-1);
  const int firstRow=arcFirstRowShown(arcMacroRow,macroMostSteps);

  // they share the width of the page
  const int macroWidth=(sideStripX-macroX)/(int)columns.size();
  const int loopMarkX=MIN(5*cell+2,(macroWidth-1)*cell); // behind the number, inside the column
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
      // AUTO: Furnace makes it from an envelope or LFO instead of steps
      String shown=hasSteps(macro)?"--":"AUTO";
      if (filled) shown=macroStepText(columns[i],macro->val[row]);
      if (arcInBlock(i,row)) c.box(x-1,y-1,macroWidth*cell-4,cell,arcColors.block);
      c.value(x,y,shown.c_str(),filled?arcColors.text:arcColors.dim,selected);
      // an arrow where the loop starts, and a line down to where it ends
      if (filled && row==macro->loop) c.text(x+loopMarkX,y,"@",arcColors.green);
      if (filled && row>macro->loop) c.box(x+loopMarkX+3,y-1,2,cell,arcColors.green);
    }
  }

  arcSetHint(macroHint(columns[arcMacroColumn],arcMacroRow));
}

// How many columns there are depends on the type of the instrument.
void FurnaceGUI::arcMoveMacro(int x, int y) {
  DivInstrument* ins=arcInstrument();
  if (ins==NULL) return;
  const int columns=(int)macroColumns(ins,e->song).size();
  arcMacroColumn=arcClamp(arcMacroColumn+x,columns-1);
  arcMacroRow=arcClamp(arcMacroRow+y,macroMostSteps-1);
}

// The one under the cursor, or NULL if it isn't made of steps.
DivInstrumentMacro* FurnaceGUI::arcCurrentMacro() {
  DivInstrument* ins=arcInstrument();
  if (ins==NULL) return NULL;
  const std::vector<MacroColumn> columns=macroColumns(ins,e->song);
  DivInstrumentMacro* macro=columns[arcClamp(arcMacroColumn,(int)columns.size()-1)].macro;
  return hasSteps(macro)?macro:NULL;
}

// Makes a macro longer. The new steps repeat the last one; the first one of all is
// "first".
static void extendMacro(DivInstrumentMacro* macro, int length, int first) {
  const int last=(macro->len>0)?macro->val[macro->len-1]:first;
  for (int i=macro->len; i<length; i++) macro->val[i]=last;
  if (length>macro->len) macro->len=length;
}

// What a new macro starts with. Volume: the loudest, because at 0 there's nothing to hear.
static int firstStep(const DivInstrument* ins, const DivInstrumentMacro* macro) {
  if (macro==&ins->std.volMacro) return loudestVolume(ins);
  if (macro==&ins->std.dutyMacro && ins->type==DIV_INS_STD) return noiseEveryPitch;
  return 0;
}

// B past the end: steps up to here. B twice on a step: the loop starts there. On the last
// step it goes back to the first: that's where a loop ends, and one step over and over
// would sound like no loop at all (Joey, 2026-12-27).
void FurnaceGUI::arcTapMacro() {
  DivInstrumentMacro* macro=arcCurrentMacro();
  if (macro==NULL) return;
  const bool doubleTap=arcIsDoubleTap();
  const int row=arcMacroRow;

  if (row>=macro->len) {
    const int first=firstStep(arcInstrument(),macro);
    e->lockEngine([macro,row,first]() {
      extendMacro(macro,row+1,first);
    });
    arcTapAt=0; // tapping again to listen isn't the start of a loop
    arcInstrumentChanged();
  } else if (doubleTap) {
    // where it already loops from: no loop
    const int start=(row==macro->len-1)?0:row;
    const bool stops=(macro->loop==start);
    macro->loop=stops?macroNone:start;
    arcInstrumentChanged();
    arcSay(stops?"NO LOOP":("LOOPS FROM "+arcHexOr(start,"")+" TO "+arcHexOr(macro->len-1,"")));
  }
  arcPlayInstrument();
}

// A step that goes up or down, as far as it can. "fits" is false if that's not all the way.
static int changedStep(const MacroColumn& column, int step, int amount, bool& fits) {
  const bool fixed=isFixedNote(column,step);
  const int value=(fixed?(step^fixedNote):step)+amount;
  const int lowest=fixed?0:column.min;
  const int changed=MAX(lowest,MIN(value,column.max));
  fits=(changed==value);
  return fixed?(changed^fixedNote):changed;
}

// A step is only heard from the start of a note, and a short sound is over by now: play it
// again after every change (Joey, 2027-01-01).
void FurnaceGUI::arcMacroStepsChanged() {
  arcInstrumentChanged();
  if (arcListen) arcPlayInstrument();
}

// B + D-pad on a step.
void FurnaceGUI::arcChangeMacro(int small, int big) {
  DivInstrumentMacro* macro=arcCurrentMacro();
  if (macro==NULL || arcMacroRow>=macro->len) return;
  const std::vector<MacroColumn> columns=macroColumns(arcInstrument(),e->song);
  const MacroColumn& column=columns[arcClamp(arcMacroColumn,(int)columns.size()-1)];

  int& step=macro->val[arcMacroRow];
  bool fits=false; // for one step, going as far as it can is fine
  step=changedStep(column,step,small+big*column.bigStep,fits);
  arcMacroStepsChanged();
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

// --- MACRO: blocks ---

// From the first to the last step: of the cursor's column, or of the longest one.
ArcRect FurnaceGUI::arcMacroArea(bool everyColumn) {
  DivInstrument* ins=arcInstrument();
  if (ins==NULL) return {0,0,0,-1}; // nothing
  const std::vector<MacroColumn> columns=macroColumns(ins,e->song);
  const int lastColumn=(int)columns.size()-1;
  const int current=arcClamp(arcMacroColumn,lastColumn);

  ArcRect area={everyColumn?0:current,0,everyColumn?lastColumn:current,-1};
  for (int i=area.left; i<=area.right; i++) {
    if (hasSteps(columns[i].macro)) area.bottom=MAX(area.bottom,columns[i].macro->len-1);
  }
  return area;
}

// Where the loop starts (or the release), after some of the steps were taken out.
static int markAfterRemoving(int mark, int top, int bottom, int length) {
  if (mark==macroNone) return macroNone;
  if (mark>bottom) {
    mark-=bottom-top+1;
  } else if (mark>top) {
    mark=top;
  }
  return (mark<length)?mark:macroNone;
}

// Takes steps out of a macro; the ones below move up.
static void removeSteps(DivInstrumentMacro* macro, int top, int bottom) {
  const int removed=bottom-top+1;
  for (int i=bottom+1; i<macro->len; i++) macro->val[i-removed]=macro->val[i];
  macro->len-=removed;
  macro->loop=markAfterRemoving(macro->loop,top,bottom,macro->len);
  macro->rel=markAfterRemoving(macro->rel,top,bottom,macro->len);
}

// B + A, or B or A in a block. The loop comes along if all of it is in there. Cutting
// takes the steps out, because a macro can't have gaps.
void FurnaceGUI::arcCopyMacro(bool cut) {
  DivInstrument* ins=arcInstrument();
  if (ins==NULL) return;
  const ArcRect marked=arcMarked();
  const std::vector<MacroColumn> columns=macroColumns(ins,e->song);

  std::vector<ArcMacroPart> copied;
  for (int i=marked.left; i<=marked.right && i<(int)columns.size(); i++) {
    DivInstrumentMacro* macro=columns[i].macro;
    const int bottom=MIN(marked.bottom,macro->len-1);
    if (!hasSteps(macro) || marked.top>bottom) continue; // nothing in this column

    ArcMacroPart part;
    part.label=columns[i].label;
    part.steps.assign(macro->val+marked.top,macro->val+bottom+1);
    const bool hasLoop=(macro->loop>=marked.top && macro->loop<macro->len && bottom==macro->len-1);
    if (hasLoop) part.loop=macro->loop-marked.top;
    copied.push_back(part);

    if (cut) e->lockEngine([macro,marked,bottom]() {
      removeSteps(macro,marked.top,bottom);
    });
  }
  if (copied.empty()) {
    arcSay("NO STEPS HERE");
    return;
  }
  arcMacroClip=copied;
  if (cut) arcInstrumentChanged();
  arcSay(cut?"CUT   L2: UNDO":"COPIED");
}

// A copied step, as far as this column can go. Fixed notes only mean something in an
// arpeggio.
static int fitStep(const MacroColumn& column, int step) {
  const bool isFixed=((step^(step>>1))&fixedNote)!=0;
  if (isFixed && isArpeggio(column)) return step;
  if (isFixed) step^=fixedNote;
  return MAX(column.min,MIN(step,column.max));
}

// C twice: over what's there, from the cursor down. One column goes wherever the cursor
// is, also in another instrument. Several go back to their own kind, as in PHRASE.
void FurnaceGUI::arcPasteMacro() {
  DivInstrument* ins=arcInstrument();
  if (ins==NULL) return;
  if (arcMacroClip.empty()) {
    arcSay("COPY FIRST: HOLD B, TAP A");
    return;
  }
  const std::vector<MacroColumn> columns=macroColumns(ins,e->song);
  const int current=arcClamp(arcMacroColumn,(int)columns.size()-1);
  const int top=arcMacroRow;

  bool pasted=false;
  for (const ArcMacroPart& part: arcMacroClip) {
    for (int i=0; i<(int)columns.size(); i++) {
      const bool isTarget=(arcMacroClip.size()==1)?(i==current):(part.label==columns[i].label);
      const MacroColumn& column=columns[i];
      DivInstrumentMacro* macro=column.macro;
      if (!isTarget || !hasSteps(macro)) continue;

      e->lockEngine([&part,&column,macro,top]() {
        // it may start below the last step, and go on past it
        const int end=MIN(top+(int)part.steps.size(),macroMostSteps);
        extendMacro(macro,end,fitStep(column,part.steps[0]));
        for (int row=top; row<end; row++) macro->val[row]=fitStep(column,part.steps[row-top]);
        // a loop runs to the end of the macro, so it only fits there
        if (part.loop>=0 && end==macro->len && top+part.loop<end) macro->loop=top+part.loop;
      });
      pasted=true;
    }
  }
  if (!pasted) {
    arcSay("THAT DOESN'T FIT HERE");
    return;
  }
  arcInstrumentChanged();
  arcSay("PASTED   L2: UNDO");
}

// B held in a block, D-pad: the marked steps of the first column, all or none of them.
void FurnaceGUI::arcChangeMacroBlock(const ArcRect& marked, int small, int big) {
  DivInstrument* ins=arcInstrument();
  if (ins==NULL) return;
  const std::vector<MacroColumn> columns=macroColumns(ins,e->song);
  const MacroColumn& column=columns[arcClamp(marked.left,(int)columns.size()-1)];
  DivInstrumentMacro* macro=column.macro;
  const int bottom=MIN(marked.bottom,macro->len-1);
  if (!hasSteps(macro) || marked.top>bottom) {
    arcSay(arcNothingToChange);
    return;
  }

  // work it out first
  std::vector<int> steps;
  for (int row=marked.top; row<=bottom; row++) {
    bool fits=false;
    steps.push_back(changedStep(column,macro->val[row],small+big*column.bigStep,fits));
    if (!fits) {
      arcSay(arcTooFar);
      return;
    }
  }
  // then change
  for (size_t i=0; i<steps.size(); i++) macro->val[marked.top+i]=steps[i];
  arcMacroStepsChanged();
}
