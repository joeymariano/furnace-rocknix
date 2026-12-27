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

// The ARC-D's pages for recorded and drawn sounds (see arcTracker.cpp):
//
//   SAMPLE   one sample: trim, loop, effects, and making an instrument of it
//   WAVE     one wavetable, drawn step by step (not used by the Genesis chips)

#include "arcTracker.h"

// --- SAMPLE -----------------------------------------------------------------------

// In characters. The settings are close together so that the waveform can be tall.
static const int waveformTop=6, waveformRows=13;
static const int settingsTop=20, toolsTop=24, totalsY=27;
static const int leftX=1, leftValueX=7, rightX=19, rightValueX=25;

// The current one, or NULL if the song has none.
DivSample* FurnaceGUI::arcSample() {
  if (curSample<0 || curSample>=(int)e->song.sample.size()) return NULL;
  return e->song.sample[curSample];
}

// Every other sample starts with nothing marked.
void FurnaceGUI::arcSelectSample(int which) {
  curSample=arcClamp(which,(int)e->song.sample.size()-1);
  sampleSelStart=-1; // no part marked: all of it
  sampleSelEnd=-1;
  updateSampleTex=true;
}

// Furnace's own sample tools, on the part between START and END.
void FurnaceGUI::arcSampleAction(int action) {
  const DivSample* sample=arcSample();
  if (sample->depth!=DIV_SAMPLE_DEPTH_8BIT && sample->depth!=DIV_SAMPLE_DEPTH_16BIT) {
    arcSay("ONLY FOR 8 AND 16 BIT SAMPLES");
    return;
  }
  doAction(action);
  arcSay("DONE   L2: UNDO");
}

// Every sample on its own note, from C-4 up. As on GENMDDJ: one drum kit.
void FurnaceGUI::arcMakeKit() {
  const int created=e->addInstrument(-1,DIV_INS_AMIGA);
  if (created<0) {
    arcSay("TOO MANY INSTRUMENTS");
    return;
  }
  setCurIns(created);
  DivInstrument* kit=e->song.ins[created];
  kit->type=DIV_INS_AMIGA;
  kit->name="DRUM KIT";
  kit->amiga.useNoteMap=true;
  for (int i=0; i<(int)e->song.sample.size() && arcAuditionNote+i<arcNoteCount; i++) {
    DivInstrumentAmiga::SampleMap& key=kit->amiga.noteMap[arcAuditionNote+i];
    key.map=i;
    key.freq=arcAuditionNote; // at its own speed, whatever the note
  }
  MARK_MODIFIED
  arcSay("DRUM KIT IS INSTRUMENT "+arcHexOr(created,""));
}

// From top to bottom: number and name, files, the marked part, the loop, the tools.
std::vector<ArcField> FurnaceGUI::arcSampleFields() {
  std::vector<ArcField> fields;
  const ArcField load=arcButtonField("ADD",1,4,"B: ADD A SAMPLE FROM A FILE",[this]() {
    arcShowSoundFiles(ARC_FILES_SAMPLES,false);
  });

  DivSample* sample=arcSample();
  if (sample==NULL) {
    fields.push_back(load);
    return fields;
  }

  ArcField number=arcNumberField("SMP",1,5,2,arcHexOr(curSample,""),curSample,0,(int)e->song.sample.size()-1,16,"HOLD B: CHOOSE   B: LISTEN",[this](int value) {
    arcSelectSample(value);
  });
  number.color=arcColors.cyan;
  number.inSong=false;
  fields.push_back(number);
  fields.push_back(arcNameField("",8,8,2,sample->name));

  fields.push_back(load);
  fields.push_back(arcButtonField("OPEN",6,4,"B: OPEN A FILE OVER THIS ONE",[this]() {
    arcShowSoundFiles(ARC_FILES_SAMPLES,true);
  }));
  fields.push_back(arcButtonField("SAVE",13,4,"B: SAVE IT TO A FILE",[this]() {
    arcSaveSound(ARC_FILES_SAMPLES);
  }));
  fields.push_back(arcButtonField("INSTR",28,toolsTop,"B: MAKE AN INSTRUMENT FROM IT",[this]() {
    doAction(GUI_ACTION_SAMPLE_MAKE_INS);
    arcSay("IT IS INSTRUMENT "+arcHexOr(curIns,""));
  }));
  fields.push_back(arcButtonField("KIT",28,toolsTop+1,"B: DRUM KIT FROM ALL SAMPLES",[this]() {
    arcMakeKit();
  }));
  fields.push_back(arcButtonField("CLONE",19,4,"B: MAKE A COPY",[this]() {
    doAction(GUI_ACTION_SAMPLE_LIST_DUPLICATE);
    arcSelectSample(curSample);
    arcSay("CLONED TO "+arcHexOr(curSample,""));
  }));
  fields.push_back(arcButtonField("DELETE",27,4,"B: REMOVE IT FROM THE SONG",[this]() {
    if (!arcAskTwice("DELETE THIS SAMPLE? B: SURE")) return;
    doAction(GUI_ACTION_SAMPLE_LIST_DELETE);
    arcSelectSample(curSample);
    arcSay("DELETED");
  }));

  // a setting that Furnace's sample undo covers
  const int length=sample->samples;
  const auto addSetting=[&](const char* label, int labelX, int x, int y, const String& shown, int value, int min, int max, const char* hint, const std::function<void(int)>& set) {
    ArcField f=arcNumberField(label,labelX,x,y,shown,value,min,max,1,hint,[this,sample,set](int changed) {
      sample->prepareUndo(false);
      e->lockEngine([set,changed]() {
        set(changed);
      });
      e->renderSamplesP(curSample);
    });
    if (max==length) { // a place in the sample: about 1/256 or 1/16 of it at a time
      f.step=MAX(1,length/256);
      f.bigStep=MAX(1,length/16);
    }
    fields.push_back(f);
  };

  // marking a part isn't a change to the song
  const int start=MAX(0,sampleSelStart), end=(sampleSelEnd>0)?sampleSelEnd:length;
  const auto addMark=[&](const char* label, int labelX, int x, int value, const char* hint, const std::function<void(int)>& set) {
    ArcField f=arcNumberField(label,labelX,x,settingsTop,fmt::sprintf("%d",value),value,0,length,MAX(1,length/16),hint,set);
    f.step=MAX(1,length/256);
    f.inSong=false;
    fields.push_back(f);
  };
  addMark("START",leftX,leftValueX,start,"THE PART TO TRIM OR CHANGE",[this,end](int value) {
    sampleSelStart=MIN(value,end-1);
    sampleSelEnd=end;
  });
  addMark("END",rightX,rightValueX,end,"THE PART TO TRIM OR CHANGE",[this,start](int value) {
    sampleSelStart=start;
    sampleSelEnd=MAX(value,start+1);
  });

  static const char* const loopNames[]={"OFF","FORWARD","BACKWARD","PINGPONG"};
  const int loop=sample->loop?(1+arcClamp(sample->loopMode,2)):0;
  addSetting("LOOP",leftX,leftValueX,settingsTop+1,loopNames[loop],loop,0,3,"REPEAT WHILE THE NOTE PLAYS",[sample,length](int value) {
    sample->loop=(value>0);
    if (value==0) return;
    sample->loopMode=(DivSampleLoopMode)(value-1);
    if (sample->loopStart<0) sample->loopStart=0;
    if (sample->loopEnd<=sample->loopStart) sample->loopEnd=length;
  });
  ArcField rate=arcNumberField("RATE",rightX,rightValueX,settingsTop+1,fmt::sprintf("%d",sample->centerRate),sample->centerRate,100,384000,1000,"SPEED AT C-4: HIGHER IS FASTER",[this,sample](int value) {
    sample->prepareUndo(false);
    sample->centerRate=value;
    e->notifyPitchTable();
  });
  rate.step=50;
  fields.push_back(rate);
  if (sample->loop) {
    addSetting("FROM",leftX,leftValueX,settingsTop+2,fmt::sprintf("%d",sample->loopStart),sample->loopStart,0,length,"WHERE THE LOOP STARTS",[sample](int value) {
      sample->loopStart=MIN(value,sample->loopEnd-1);
    });
    addSetting("TO",rightX,rightValueX,settingsTop+2,fmt::sprintf("%d",sample->loopEnd),sample->loopEnd,0,length,"WHERE THE LOOP ENDS",[sample](int value) {
      sample->loopEnd=MAX(value,sample->loopStart+1);
    });
  }

  struct SampleTool {
    const char* label;
    int x, y;
    const char* hint;
    int action;
  };
  static const SampleTool tools[]={
    {"TRIM",1,toolsTop,"B: KEEP ONLY START TO END",GUI_ACTION_SAMPLE_TRIM},
    {"LOUDER",10,toolsTop,"B: AS LOUD AS IT CAN BE",GUI_ACTION_SAMPLE_NORMALIZE},
    {"REVERSE",19,toolsTop,"B: BACKWARDS",GUI_ACTION_SAMPLE_REVERSE},
    {"FADE IN",1,toolsTop+1,"B: FROM SILENT TO FULL",GUI_ACTION_SAMPLE_FADE_IN},
    {"FADE OUT",10,toolsTop+1,"B: FROM FULL TO SILENT",GUI_ACTION_SAMPLE_FADE_OUT}
  };
  for (const SampleTool& i: tools) {
    const int action=i.action;
    fields.push_back(arcButtonField(i.label,i.x,i.y,i.hint,[this,action]() {
      arcSampleAction(action);
    }));
  }
  return fields;
}

// One value of the sample, from -1 to 1.
static float sampleAt(const DivSample* sample, unsigned int pos) {
  if (sample->depth==DIV_SAMPLE_DEPTH_16BIT && sample->data16!=NULL) return sample->data16[pos]/32768.0f;
  if (sample->data8!=NULL && pos<sample->length8) return sample->data8[pos]/128.0f;
  return 0.0f;
}

// From row "top" down: as tall as on SAMPLE, or less if the page ends first. The part
// from start to end is lit up.
void arcDrawSampleShape(const ArcCanvas& c, const DivSample* sample, int top, int start, int end) {
  const int x=pageX*cell, y=top*cell, width=pageWidth*cell, height=MIN(waveformRows*cell,pageBottom-y);
  c.box(x,y,width,height,arcColors.panel);
  const unsigned int length=(sample==NULL)?0:sample->samples;
  if (length==0) return;

  const auto dotOf=[&](int pos) {
    return x+(int)((long long)pos*(width-1)/length);
  };
  const unsigned int lookPerDot=16; // enough to see the shape, however long it is
  for (int i=0; i<width; i++) {
    const unsigned int from=(unsigned long long)i*length/width, to=(unsigned long long)(i+1)*length/width;
    const unsigned int step=MAX(1u,(to-from)/lookPerDot);
    float low=sampleAt(sample,from), high=low;
    for (unsigned int j=from; j<to; j+=step) {
      low=MIN(low,sampleAt(sample,j));
      high=MAX(high,sampleAt(sample,j));
    }
    const int highest=(int)((1.0f-high)*0.5f*(height-1)), lowest=(int)((1.0f-low)*0.5f*(height-1));
    const bool marked=((int)from>=start && (int)from<end);
    c.box(x+i,y+highest,1,lowest-highest+1,marked?arcColors.green:arcColors.dim);
  }
  if (sample->loop) {
    c.box(dotOf(sample->loopStart),y,1,height,arcColors.purple);
    c.box(dotOf(sample->loopEnd),y,1,height,arcColors.purple);
  }
}

// The sample's shape between its fields, and how much room all of them take.
void FurnaceGUI::drawArcSample(const ArcCanvas& c) {
  sampleEditOpen=true; // Furnace only undoes sample changes while its editor is open
  if (arcSample()!=NULL) arcMatchSampleName(arcSample());
  std::vector<ArcField> fields=arcSampleFields();
  const DivSample* sample=arcSample();
  if (sample==NULL) {
    drawArcTitle(c,"SAMPLE","--","NO SAMPLES YET");
    drawArcFields(c,fields);
    return;
  }
  drawArcTitle(c,"SAMPLE",arcHexOr(curSample,""),sample->name);
  arcDrawSampleShape(c,sample,waveformTop,MAX(0,sampleSelStart),(sampleSelEnd>0)?sampleSelEnd:(int)sample->samples);

  // the Genesis plays samples as 8-bit: one byte each
  unsigned int total=0;
  for (const DivSample* i: e->song.sample) total+=i->samples;
  const float seconds=(sample->centerRate>0)?((float)sample->samples/sample->centerRate):0.0f;
  c.text(cell,totalsY*cell,fmt::sprintf("%.2f SEC  %dK  ALL SAMPLES %dK",seconds,(sample->samples+1023)/1024,(total+1023)/1024).c_str(),arcColors.dim);
  drawArcFields(c,fields);
}

// --- WAVE -------------------------------------------------------------------------

static const int waveStepsShown=pageWidth, waveTop=6; // in characters
static const int waveSettingCount=7; // the fields before the steps

// The current one, or NULL if the song has none.
DivWavetable* FurnaceGUI::arcWave() {
  if (curWave<0 || curWave>=(int)e->song.wave.size()) return NULL;
  return e->song.wave[curWave];
}

// The closest one there is.
void FurnaceGUI::arcSelectWave(int which) {
  curWave=arcClamp(which,(int)e->song.wave.size()-1);
}

// Whether any of the song's chips plays waves. The Genesis's don't.
bool FurnaceGUI::arcChipsUseWaves() {
  for (int i=0; i<e->song.systemLen; i++) {
    const DivSysDef* chip=e->getSystemDef(e->song.system[i]);
    if (chip!=NULL && chip->waveHeight>0) return true;
  }
  return false;
}

// In the size the song's first chip with waves wants. Furnace's own action asks which
// size if there are several such chips, in a window that isn't shown here.
void FurnaceGUI::arcNewWave() {
  int length=32, height=32;
  for (int i=0; i<e->song.systemLen; i++) {
    const DivSysDef* chip=e->getSystemDef(e->song.system[i]);
    if (chip==NULL || chip->waveHeight==0) continue;
    if (chip->waveWidth>0) length=chip->waveWidth; // 0: any length will do
    height=chip->waveHeight;
    break;
  }

  const int created=e->addWave();
  if (created<0) {
    arcSay("TOO MANY WAVES");
    return;
  }
  curWave=created;
  DivWavetable* wave=e->song.wave[created];
  e->lockEngine([wave,length,height]() {
    wave->len=length;
    wave->max=height-1;
    for (int i=0; i<length; i++) wave->data[i]=i*height/length; // a saw: something to hear
  });
  notifyWaveChange=true;
  MARK_MODIFIED
  arcSay("NEW WAVE "+arcHexOr(created,""));
}

// The step under the cursor, or -1 on the settings above.
int FurnaceGUI::arcWaveStep() {
  const int step=arcFieldAt[ARC_PAGE_WAVE]-waveSettingCount;
  return (arcWave()!=NULL && step>=0)?arcClamp(step,arcWave()->len-1):-1;
}

// Keeps the cursor in the middle of a wave that's wider than the page.
static int firstWaveStepShown(int step, int length) {
  return MAX(0,MIN(step-waveStepsShown/2,length-waveStepsShown));
}

// The settings on top, then every step of the wave.
std::vector<ArcField> FurnaceGUI::arcWaveFields() {
  std::vector<ArcField> fields;
  const ArcField add=arcButtonField("NEW",1,4,"B: NEW WAVE",[this]() {
    arcNewWave();
  });
  DivWavetable* wave=arcWave();
  if (wave==NULL) {
    fields.push_back(add);
    return fields;
  }

  ArcField number=arcNumberField("WAVE",1,6,2,arcHexOr(curWave,""),curWave,0,(int)e->song.wave.size()-1,16,"HOLD B: CHOOSE   B: LISTEN",[this](int value) {
    arcSelectWave(value);
  });
  number.color=arcColors.cyan;
  number.inSong=false;
  fields.push_back(number);
  fields.push_back(add);
  fields.push_back(arcButtonField("CLONE",9,4,"B: MAKE A COPY",[this]() {
    doAction(GUI_ACTION_WAVE_LIST_DUPLICATE);
    arcSay("CLONED TO "+arcHexOr(curWave,""));
  }));
  fields.push_back(arcButtonField("OPEN",20,4,"B: OPEN A FILE OVER THIS ONE",[this]() {
    arcShowSoundFiles(ARC_FILES_WAVES,true);
  }));
  fields.push_back(arcButtonField("SAVE",29,4,"B: SAVE IT TO A FILE",[this]() {
    arcSaveSound(ARC_FILES_WAVES);
  }));
  const auto addSize=[&](const char* label, int labelX, int x, int value, int max, const char* hint, const std::function<void(int)>& set) {
    fields.push_back(arcNumberField(label,labelX,x,2,fmt::sprintf("%d",value),value,1,max,16,hint,[this,set](int changed) {
      e->lockEngine([set,changed]() {
        set(changed);
      });
      notifyWaveChange=true;
    }));
  };
  addSize("LENGTH",11,18,wave->len,256,"HOW MANY STEPS",[wave](int value) {
    for (int i=wave->len; i<value; i++) wave->data[i]=0;
    wave->len=value;
  });
  addSize("HEIGHT",23,30,wave->max+1,256,"HOW MANY LEVELS",[wave](int value) {
    wave->max=value-1;
    for (int i=0; i<wave->len; i++) wave->data[i]=MIN(wave->data[i],wave->max);
  });

  // drawArcWave shows the steps itself; they're fields for the cursor to go to
  for (int i=0; i<wave->len; i++) {
    ArcField step;
    step.labelX=step.x=pageX+i;
    step.y=waveTop;
    step.hint="HOLD B: DRAW  HOLD B, TAP C: SHAPE";
    fields.push_back(step);
  }
  return fields;
}

// One bar per step. The title shows the number of the step under the cursor.
void FurnaceGUI::drawArcWave(const ArcCanvas& c) {
  std::vector<ArcField> fields=arcWaveFields();
  const DivWavetable* wave=arcWave();
  const char* note=arcChipsUseWaves()?"":"CHIPS DON'T USE IT";
  if (wave==NULL) {
    drawArcTitle(c,"WAVE","--",note);
    drawArcFields(c,fields);
    return;
  }

  const int step=arcWaveStep(), first=firstWaveStepShown(MAX(0,step),wave->len);
  drawArcTitle(c,"WAVE",step<0?"":fmt::sprintf("%d",wave->data[step]),note);

  const int top=waveTop*cell, height=pageBottom-top;
  const int stepWidth=MAX(cell,waveStepsShown*cell/wave->len); // short waves get wider steps
  c.box(pageX*cell,top,pageWidth*cell,height,arcColors.panel);
  for (int i=0; i<waveStepsShown && first+i<wave->len; i++) {
    const int x=pageX*cell+i*stepWidth;
    const int level=1+wave->data[first+i]*(height-1)/MAX(1,wave->max);
    const bool selected=(first+i==step);
    if (selected) c.box(x,top,stepWidth-1,height,arcColors.block);
    c.box(x,pageBottom-level,stepWidth-1,level,selected?arcColors.pink:arcColors.green);
  }
  drawArcFields(c,fields);
}

// GENMDDJ's pen: up and down change the step, left and right draw on with the
// same level.
void FurnaceGUI::arcChangeWave(int across, int up) {
  DivWavetable* wave=arcWave();
  const int step=arcWaveStep();
  if (wave==NULL || step<0) {
    arcChangeField(across,up);
    return;
  }
  const int level=arcClamp(wave->data[step]+up,wave->max);
  const int target=arcClamp(step+across,wave->len-1);
  e->lockEngine([wave,target,level]() {
    wave->data[target]=level;
  });
  arcFieldAt[ARC_PAGE_WAVE]=waveSettingCount+target;
  notifyWaveChange=true;
  MARK_MODIFIED
}

// B held, C on a step: a ready-made shape, another one each time.
void FurnaceGUI::arcStampWave() {
  static const char* const names[]={"SINE","TRIANGLE","SAW","SQUARE","PULSE 25%"};
  const int shapeCount=sizeof(names)/sizeof(names[0]);
  DivWavetable* wave=arcWave();
  if (arcWaveStep()<0) return; // on the settings above, no hint says this

  const int shape=arcWaveShape;
  arcWaveShape=(arcWaveShape+1)%shapeCount;
  e->lockEngine([wave,shape]() {
    for (int i=0; i<wave->len; i++) {
      const float at=(float)i/wave->len; // 0 to 1
      float level=0.0f; // 0 to 1
      switch (shape) {
        case 0: level=0.5f+0.5f*sinf(at*2.0f*(float)M_PI); break;
        case 1: level=1.0f-fabsf(at*2.0f-1.0f); break;
        case 2: level=(float)i/MAX(1,wave->len-1); break;
        case 3: level=(at<0.5f)?1.0f:0.0f; break;
        case 4: level=(at<0.25f)?1.0f:0.0f; break;
      }
      wave->data[i]=(int)(level*wave->max+0.5f);
    }
  });
  notifyWaveChange=true;
  MARK_MODIFIED
  arcSay(names[shape]);
}
