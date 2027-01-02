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

// PROJECT on the ARC-D (see arcTracker.cpp): the song's name, speed and size, and the
// chips that play it. Furnace's engine does the work on the chips; this file has the
// list, its menus, and what to clean up afterwards.
//
// A new console or chip only needs a line in chipChoices().

#include "arcTracker.h"

// Where things are, in characters
static const int leftValueX=10, secondSpeedX=14, rightX=18, rightValueX=27;
static const int chipButtonsY=13, chipHeadingsY=15, chipsTop=16, removeX=15;
static const int chipNameLength=17, chipVolumeX=20, chipPanningX=27;
static const int chipRows=pageBottom/cell-chipsTop; // how many chips fit
static const int fieldsPerChip=3; // name, volume and panning

// Something to choose from the menus. Furnace's own list has over a hundred chips; this
// one has those that INSTR and MACRO know how to work with.
struct ChipChoice {
  FurnaceGUISysDef system; // its name and chips
  bool isConsole; // can be chosen for a new song
};

// Made on first use: Furnace's engine has to be there first. Every chip starts at 100%
// (Joey, 2026-12-26). The Virtual Boy's speed is that of Furnace's preset.
static const std::vector<ChipChoice>& chipChoices() {
  static const std::vector<ChipChoice> choices={
    {FurnaceGUISysDef("GENESIS",{{DIV_SYSTEM_YM2612,1.0f,0.0f,""},{DIV_SYSTEM_SMS,1.0f,0.0f,""}}),true},
    {FurnaceGUISysDef("GAME BOY",{{DIV_SYSTEM_GB,1.0f,0.0f,""}}),true},
    {FurnaceGUISysDef("NES",{{DIV_SYSTEM_NES,1.0f,0.0f,""}}),true},
    {FurnaceGUISysDef("VIRTUAL BOY",{{DIV_SYSTEM_VBOY,1.0f,0.0f,""}},"tickRate=50.2734877734878"),true},
    {FurnaceGUISysDef("GENESIS FM",{{DIV_SYSTEM_YM2612,1.0f,0.0f,""}}),false},
    {FurnaceGUISysDef("GENESIS PSG",{{DIV_SYSTEM_SMS,1.0f,0.0f,""}}),false}
  };
  return choices;
}

// "6 CHANNELS"
static String channelText(int channels) {
  return fmt::sprintf("%d CHANNEL%s",channels,channels==1?"":"S");
}

// Our short name for one of the song's chips, or else Furnace's.
String FurnaceGUI::arcChipName(int chip) {
  const DivSystem system=e->song.system[chip];
  for (const ChipChoice& i: chipChoices()) {
    if (i.system.orig.size()==1 && i.system.orig[0].sys==system) return i.system.name;
  }
  return arcUpperCase(e->getSystemName(system)).substr(0,chipNameLength);
}

// --- the page ---------------------------------------------------------------------

// The song's settings in two columns, then its chips.
std::vector<ArcField> FurnaceGUI::arcProjectFields() {
  std::vector<ArcField> fields;
  DivSubSong* sub=e->curSubSong;

  // The player reads these numbers too, so it has to wait while one changes. The song's
  // length in time may be different afterwards.
  const auto addNumber=[&](const char* label, const ArcPlace& at, const String& shown,
    const ArcRange& range, const char* hint, const ArcSetter& set) {
    fields.push_back(arcNumberField(label,at,shown,range,hint,[this,set](int changed) {
      e->lockEngine([set,changed]() {
        set(changed);
      });
      recalcTimestamps=true;
    }));
  };
  // a number shown as it is, in the left or the right column
  const auto addLeft=[&](const char* label, int y, const ArcRange& range, const char* hint, const ArcSetter& set) {
    addNumber(label,{1,leftValueX,y},fmt::sprintf("%d",range.value),range,hint,set);
  };
  const auto addRight=[&](const char* label, int y, const ArcRange& range, const char* hint, const ArcSetter& set) {
    addNumber(label,{rightX,rightValueX,y},fmt::sprintf("%d",range.value),range,hint,set);
  };

  fields.push_back(arcNameField("SONG",{1,leftValueX,2},e->song.name));
  fields.push_back(arcNameField("AUTHOR",{1,leftValueX,4},e->song.author));

  // how fast: a song that swings has a second speed, for every other row
  const bool swings=(sub->speeds.len>1);
  addLeft("SPEED",7,{sub->speeds.val[0],1,255,4},"TICKS PER ROW: LOWER IS FASTER",[sub](int value) {
    sub->speeds.val[0]=value;
  });
  addNumber("SWING",{rightX,rightValueX,7},swings?"ON":"OFF",{swings,0,1,1},
    "ON: EVERY OTHER ROW HAS ITS OWN SPEED",[sub](int value) {
    // it starts out even
    if (value==1 && sub->speeds.len<2) sub->speeds.val[1]=sub->speeds.val[0];
    sub->speeds.len=value+1;
  });
  // after SWING in the list, although it's shown before it: fields are counted from the
  // start, so turning SWING off would leave the cursor on another one
  if (swings) {
    const int second=sub->speeds.val[1];
    addNumber("",{secondSpeedX,secondSpeedX,7},fmt::sprintf("%d",second),{second,1,255,4},
      "THE SPEED OF EVERY OTHER ROW",[sub](int value) {
      sub->speeds.val[1]=value;
    });
  }
  addLeft("TEMPO N",9,{sub->virtualTempoN,1,255,10},"FINE TEMPO: LOWER IS SLOWER",[sub](int value) {
    sub->virtualTempoN=value;
  });
  addRight("TEMPO D",9,{sub->virtualTempoD,1,255,10},"FINE TEMPO: N DIVIDED BY D",[sub](int value) {
    sub->virtualTempoD=value;
  });

  // how long the patterns are, and which rows SONG and PHRASE shade
  addLeft("ROWS",11,{sub->patLen,1,DIV_MAX_PATTERNS,16},"ROWS IN EVERY PATTERN",[sub](int value) {
    sub->patLen=value;
  });
  addRight("BEAT",11,{sub->hilightA,1,64,4},"ROWS IN A BEAT",[sub](int value) {
    sub->hilightA=value;
  });

  arcAddChipFields(fields);
  return fields;
}

// ADD and REMOVE, then a row per chip. The menus count on a chip's three fields being
// together (arcMoveChip).
void FurnaceGUI::arcAddChipFields(std::vector<ArcField>& fields) {
  ArcField add=arcButtonField("ADD",leftValueX,chipButtonsY,"B: MORE CHIPS, MORE CHANNELS",[this]() {
    arcOpenChipMenu(ARC_CHIPS_ADD);
  });
  add.label="CHIPS";
  add.labelX=1;
  fields.push_back(add);
  fields.push_back(arcButtonField("REMOVE",removeX,chipButtonsY,"B: CHOOSE A CHIP TO TAKE OUT",[this]() {
    if (e->song.systemLen<=1) {
      arcSay("A SONG NEEDS AT LEAST ONE CHIP");
      return;
    }
    arcOpenChipMenu(ARC_CHIPS_REMOVE);
  }));

  for (int i=0; i<MIN((int)e->song.systemLen,chipRows); i++) {
    const int y=chipsTop+i;

    // its name opens its menu
    const String hint="B: CHANGE, MOVE OR REMOVE  "+channelText(e->song.systemChans[i]);
    ArcField name=arcButtonField(arcChipName(i).c_str(),1,y,hint.c_str(),[this,i]() {
      arcOpenChipMenu(ARC_CHIPS_ONE,i);
    });
    name.color=arcColors.cyan;
    fields.push_back(name);

    // Furnace has its volume from 0 to 2, below 0 if its mixer turned the sound upside
    // down (keep that)
    float& volume=e->song.systemVol[i];
    const bool upsideDown=(volume<0.0f);
    const int percent=(int)(fabsf(volume)*100.0f+0.5f);
    const ArcPlace volumeAt={chipVolumeX,chipVolumeX,y};
    fields.push_back(arcNumberField("",volumeAt,fmt::sprintf("%d%%",percent),{percent,0,200,10},
      "HOLD B: HOW LOUD THIS CHIP IS",[&volume,upsideDown](int value) {
      volume=(upsideDown?-0.01f:0.01f)*value;
    }));

    // from -100, all left, to 100, all right
    float& panning=e->song.systemPan[i];
    const int side=(int)roundf(panning*100.0f);
    const String shown=(side==0)?"MIDDLE":fmt::sprintf("%s%d",side<0?"L":"R",abs(side));
    const ArcPlace panningAt={chipPanningX,chipPanningX,y};
    ArcField pan=arcNumberField("",panningAt,shown,{side,-100,100,50},"HOLD B: LEFT OR RIGHT",[&panning](int value) {
      panning=value*0.01f;
    });
    pan.step=5;
    fields.push_back(pan);
  }
}

// Its fields, and the headings of the list of chips.
void FurnaceGUI::drawArcProject(const ArcCanvas& c) {
  std::vector<ArcField> fields=arcProjectFields();
  // only a song made elsewhere can have more than fit
  const int hidden=(int)e->song.systemLen-chipRows;
  drawArcTitle(c,"PROJECT","",hidden>0?fmt::sprintf("%d MORE CHIPS",hidden):String(""));
  c.text(chipVolumeX*cell,chipHeadingsY*cell,"VOLUME",arcColors.dim);
  c.text(chipPanningX*cell,chipHeadingsY*cell,"PAN",arcColors.dim);
  drawArcFields(c,fields);
}

// --- the menus --------------------------------------------------------------------

// Opens one of them. "chip" is the one it's about, if it's about one.
void FurnaceGUI::arcOpenChipMenu(ArcChipMenus which, int chip) {
  arcChipMenu=which;
  arcChip=chip;
  arcMenuChoice=0;
  arcClearMessage();
}

// The one that's open, for arcMenus.cpp to draw.
ArcMenu FurnaceGUI::arcChipsMenu() {
  if (arcChip>=e->song.systemLen) arcChip=0; // the song may have changed
  switch (arcChipMenu) {
    case ARC_CHIPS_NEW_SONG: return arcNewSongMenu();
    case ARC_CHIPS_REMOVE: return arcRemoveChipMenu();
    case ARC_CHIPS_ONE: return arcOneChipMenu();
    case ARC_CHIPS_CHANGE: return arcChangeChipMenu();
    default: return arcAddChipMenu();
  }
}

// "10 CHANNELS": all chips of a console together.
String FurnaceGUI::arcChannelsOf(const FurnaceGUISysDef& system) {
  int channels=0;
  for (const FurnaceGUISysDefChip& i: system.orig) channels+=e->getChannelCount(i.sys);
  return channelText(channels);
}

// FILES > NEW: for which console? Single chips can be added on PROJECT afterwards.
ArcMenu FurnaceGUI::arcNewSongMenu() {
  ArcMenu menu;
  menu.text={"NEW SONG FOR"};
  for (const ChipChoice& i: chipChoices()) {
    if (!i.isConsole) continue;
    const FurnaceGUISysDef& system=i.system;
    menu.add(system.name,("B: START ONE WITH "+arcChannelsOf(system)).c_str(),[this,&system]() {
      arcNewSong(system);
    });
  }
  menu.addGoBack("BACK","B: LEAVE IT AS IT IS",[this]() {
    arcOpenChipMenu(ARC_CHIPS_NONE);
  });
  return menu;
}

// ADD on the page: whole consoles as well as single chips.
ArcMenu FurnaceGUI::arcAddChipMenu() {
  ArcMenu menu;
  menu.text={"ADD"};
  for (const ChipChoice& i: chipChoices()) {
    const FurnaceGUISysDef& system=i.system;
    menu.add(system.name,("B: ADD "+arcChannelsOf(system)).c_str(),[this,&system]() {
      arcAddChips(system);
    });
  }
  menu.addGoBack("BACK","B: LEAVE IT AS IT IS",[this]() {
    arcOpenChipMenu(ARC_CHIPS_NONE);
  });
  return menu;
}

// CHANGE in a chip's own menu: one chip for another, and not for the same one.
ArcMenu FurnaceGUI::arcChangeChipMenu() {
  ArcMenu menu;
  menu.text={"CHANGE "+arcChipName(arcChip)+" TO"};
  const DivSystem current=e->song.system[arcChip];
  for (const ChipChoice& i: chipChoices()) {
    const FurnaceGUISysDef& system=i.system;
    if (system.orig.size()!=1 || system.orig[0].sys==current) continue;
    menu.add(system.name,("B: USE THIS ONE, "+arcChannelsOf(system)).c_str(),[this,&system]() {
      arcChangeChip(system.orig[0].sys);
    });
  }
  // back to the menu it came from
  menu.addGoBack("BACK","B: LEAVE IT AS IT IS",[this]() {
    arcOpenChipMenu(ARC_CHIPS_ONE,arcChip);
  });
  return menu;
}

// What can be done with one chip. Only what's possible is listed.
ArcMenu FurnaceGUI::arcOneChipMenu() {
  ArcMenu menu;
  menu.text={arcChipName(arcChip)};
  menu.add("CHANGE","B: ANOTHER CHIP IN ITS PLACE",[this]() {
    arcOpenChipMenu(ARC_CHIPS_CHANGE,arcChip);
  });
  // only what is possible: the first cannot move up, the last one cannot be removed
  if (arcChip>0) menu.add("MOVE UP","B: ITS CHANNELS COME EARLIER",[this]() {
    arcMoveChip(-1);
  });
  if (arcChip<MIN((int)e->song.systemLen,chipRows)-1) menu.add("MOVE DOWN","B: ITS CHANNELS COME LATER",[this]() {
    arcMoveChip(1);
  });
  if (e->song.systemLen>1) menu.add("REMOVE","B: TAKE IT OUT OF THE SONG",[this]() {
    arcRemoveChip(arcChip);
  });
  menu.addGoBack("BACK","B: BACK TO THE PROJECT",[this]() {
    arcOpenChipMenu(ARC_CHIPS_NONE);
  });
  return menu;
}

// REMOVE on the page: which one?
ArcMenu FurnaceGUI::arcRemoveChipMenu() {
  ArcMenu menu;
  menu.text={"REMOVE"};
  for (int i=0; i<MIN((int)e->song.systemLen,chipRows); i++) {
    menu.add(arcChipName(i),("B: TAKE OUT ITS "+channelText(e->song.systemChans[i])).c_str(),[this,i]() {
      arcRemoveChip(i);
    });
  }
  menu.addGoBack("BACK","B: KEEP THEM ALL",[this]() {
    arcOpenChipMenu(ARC_CHIPS_NONE);
  });
  return menu;
}

// --- changing the chips -------------------------------------------------------------

// Before every change: the channels are about to be different ones.
void FurnaceGUI::arcBeforeChipChange() {
  arcStopNote();
  stop();
}

// After every change that worked.
void FurnaceGUI::arcChipsChanged(const String& message) {
  // Furnace only renews this when a chip is added. Without it, a chip can end up on one
  // side, or silent.
  if (e->song.patchbayAuto) e->autoPatchbayP();
  // undo steps remember channel numbers, which now belong to other channels
  undoHist.clear();
  redoHist.clear();
  if (e->song.autoSystem) autoDetectSystem();
  updateWindowTitle();
  updateROMExportAvail();
  recalcTimestamps=true;
  arcKeepCursorInSong();
  arcSelectCursor();
  MARK_MODIFIED
  arcOpenChipMenu(ARC_CHIPS_NONE);
  arcSay(message);
}

// Behind the others, so the channels there are stay where they are.
void FurnaceGUI::arcAddChips(const FurnaceGUISysDef& system) {
  if (e->song.systemLen+(int)system.orig.size()>chipRows) {
    arcSay("NO ROOM FOR MORE CHIPS");
    return;
  }
  arcBeforeChipChange();

  // Furnace can refuse one: keep those that did fit
  int added=0;
  for (const FurnaceGUISysDefChip& i: system.orig) {
    if (!e->addSystem(i.sys)) {
      showError(e->getLastError());
      break;
    }
    added++;
  }
  if (added==0) {
    arcOpenChipMenu(ARC_CHIPS_NONE);
    return;
  }
  arcChipsChanged("ADDED: "+system.name);
}

// Notes stay in their channels, and the volume and panning as they are. Only a chip with
// fewer channels loses some.
void FurnaceGUI::arcChangeChip(DivSystem chip) {
  const int lost=e->song.systemChans[arcChip]-e->getChannelCount(chip);
  if (lost>0 && !arcAskTwice("LOSE ITS LAST "+(lost==1?String("CHANNEL"):channelText(lost))+"? B: SURE")) return;

  arcBeforeChipChange();
  if (!e->changeSystem(arcChip,chip,false)) {
    showError(e->getLastError());
    return;
  }
  arcChipsChanged("NOW IT'S "+arcChipName(arcChip));
}

// Its channels and their notes move with it, and so does the cursor.
void FurnaceGUI::arcMoveChip(int direction) {
  arcBeforeChipChange();
  if (!e->swapSystem(arcChip,arcChip+direction,false)) {
    showError(e->getLastError());
    return;
  }
  arcFieldAt[ARC_PAGE_PROJECT]+=direction*fieldsPerChip;
  arcChipsChanged("MOVED");
}

// Undo can't bring it back, so it asks.
void FurnaceGUI::arcRemoveChip(int chip) {
  if (!arcAskTwice("LOSE IT AND ITS NOTES? B: SURE")) return;
  const String name=arcChipName(chip);
  arcBeforeChipChange();
  if (!e->removeSystem(chip,false)) {
    showError(e->getLastError());
    return;
  }
  // the cursor was on the last one: go to the one above
  if (arcChipMenu==ARC_CHIPS_ONE && chip>=e->song.systemLen) arcFieldAt[ARC_PAGE_PROJECT]-=fieldsPerChip;
  arcChipsChanged("REMOVED: "+name);
}
