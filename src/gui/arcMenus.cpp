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

// The ARC-D's menus over a page (see arcTracker.cpp). All of them look and work
// the same: some text and a list, B chooses and A goes back.
//
//   closing    the F button, or anything else that would close Furnace
//   dialogs    Furnace's own warnings and errors
//   exporting  how far the WAV is
//   choosing   OPTIONS > OTHER, and the chips on PROJECT (arcProject.cpp)

#include "arcTracker.h"
#include "../fileutils.h"

static const int menuColumns=30, menuTextLines=17; // the most that fits
static const int textLineHeight=cell+2, choiceHeight=2*cell; // dots

// Around what starts at x, y. Everything in dots.
void arcDrawBox(const ArcCanvas& c, int x, int y, int width, int height) {
  c.box(x-4,y-4,width,height+4,arcColors.purple);
  c.box(x-3,y-3,width-2,height+2,arcColors.panel);
}

// Breaks text into lines that fit, at spaces where possible.
std::vector<String> arcWrapText(const String& text, size_t width) {
  std::vector<String> lines;
  String line;
  // the added line break makes the last line end like all others
  for (const char i: text+"\n") {
    if (i=='\n') {
      lines.push_back(line);
      line="";
      continue;
    }
    line+=i;
    if (line.size()<=width) continue;
    // too long: break at the last space. A word longer than a line is cut
    const size_t space=line.rfind(' ');
    const size_t end=(space==String::npos || space==0)?width:space;
    lines.push_back(line.substr(0,end));
    line=line.substr(line[end]==' '?end+1:end);
  }
  // no empty lines at the end
  while (!lines.empty() && lines.back().empty()) lines.pop_back();
  return lines;
}

// --- which menu -------------------------------------------------------------------

// While one is open, the buttons go to it instead of to the page.
bool FurnaceGUI::arcMenuIsOpen() {
  return arcCloseMenu || !arcDialogText.empty() || arcExported!="" || arcOtherList || arcChipMenu!=ARC_CHIPS_NONE;
}

// The menu on screen. A dialog comes first: it needs an answer.
ArcMenu FurnaceGUI::arcOpenMenu() {
  if (!arcDialogText.empty()) return arcDialogMenu();
  if (arcExported!="") return arcExportMenu();
  if (arcCloseMenu) return arcCloseFurnaceMenu();
  if (arcChipMenu!=ARC_CHIPS_NONE) return arcChipsMenu();
  return arcOtherMenu();
}

// OPTIONS > OTHER (arcOther.cpp)
ArcMenu FurnaceGUI::arcOtherMenu() {
  ArcMenu menu;
  menu.text={"OTHER"};
  for (int i=0; arcOtherView(i)!=NULL; i++) {
    menu.add(arcOtherView(i)->title,arcOtherView(i)->hint,[this,i]() {
      arcOpenOther(i);
    });
  }
  menu.addGoBack("BACK","B: BACK TO OPTIONS",[this]() {
    arcCloseOther();
  });
  return menu;
}

// "CLOSE FURNACE?", with saving first if there's something to save.
ArcMenu FurnaceGUI::arcCloseFurnaceMenu() {
  ArcMenu menu;
  menu.text={"CLOSE FURNACE?"};
  const auto close=[this]() {
    quit=true;
  };
  // only ask about saving if something changed
  if (modified) {
    const char* saveHint=arcSavesAsNewFile()?"B: SAVE AS A NEW FILE, THEN CLOSE":"B: SAVE THIS SONG, THEN CLOSE";
    menu.add("SAVE AND CLOSE",saveHint,[this]() {
      arcSaveAndClose();
    });
    menu.add("CLOSE, DON'T SAVE","B: CLOSE WITHOUT YOUR LAST CHANGES",close);
  } else {
    menu.add("CLOSE","B: CLOSE FURNACE",close);
  }
  menu.addGoBack("KEEP WORKING","B: BACK TO YOUR SONG",[this]() {
    arcCloseMenu=false;
  });
  return menu;
}

// One of Furnace's own warnings or errors, with its choices.
ArcMenu FurnaceGUI::arcDialogMenu() {
  ArcMenu menu;
  menu.text=arcWrapText(arcUpperCase(arcDialogText),menuColumns-2);
  if (menu.text.size()>(size_t)menuTextLines) {
    menu.text.resize(menuTextLines);
    menu.text.back()="...";
  }
  // A does what Escape does on a keyboard, or the only choice there is
  const bool onlyOne=(arcDialogChoices.size()==1);
  for (const WarnChoice& i: arcDialogChoices) {
    const auto press=[this,action=i.action]() {
      arcDialogText=""; // first: the action may bring up the next dialog
      if (action) action();
    };
    const String label=arcUpperCase(_(i.name));
    if (onlyOne || i.key==ImGuiKey_Escape) {
      menu.addGoBack(label,"B: BACK TO YOUR SONG",press);
    } else {
      menu.add(label,"B: CHOOSE   A: GO BACK",press);
    }
  }
  return menu;
}

// The progress of a WAV, which can be stopped.
ArcMenu FurnaceGUI::arcExportMenu() {
  if (e->isExporting()) {
    WAKE_UP; // no power-saving sleep: the bar moves
    e->lockEngine([this]() {
      curProgress=MIN(1.0f,e->getCurTime().toDouble()/totalLength);
    });
  }
  ArcMenu menu;
  menu.text={"WRITING THE WAV: "+fmt::sprintf("%d%%",(int)(curProgress*100.0f))};
  menu.progress=curProgress;
  menu.addGoBack("STOP","B: STOP, THE WAV WON'T BE WHOLE",[this]() {
    e->haltAudioFile();
  });
  return menu;
}

// --- opening and closing them -------------------------------------------------------

// F opens the close menu, and closes it again.
void FurnaceGUI::arcToggleCloseMenu() {
  if (dialogIsOpen() || newFilePicker->isOpened()) return; // answer that first
  arcCloseOther();
  arcChipMenu=ARC_CHIPS_NONE;
  if (!arcCloseMenu && arcMenuIsOpen()) return;
  arcCloseMenu=!arcCloseMenu;
  arcMenuChoice=0;
  arcFilesMenu=false;
  arcBlock=false;
  arcLeaveSampleTool();
  arcClearMessage();
  releaseGamepad();
}

// Warnings and errors that Furnace is about to show are shown here instead.
void FurnaceGUI::arcTakeDialogs() {
  if (!arcTracker || !arcDialogText.empty()) return;
  if (warnQuit && warnAction==GUI_WARN_QUIT) {
    warnQuit=false; // "save before quitting?": the close menu asks the same
    if (!arcCloseMenu) arcToggleCloseMenu();
  } else if (warnQuit) {
    warnQuit=false;
    arcShowDialog(warnString,warnChoices);
  } else if (displayError) {
    displayError=false;
    arcShowDialog(errorString,{WarnChoice(_N("OK"),ImGuiKey_Escape,NULL)});
  }
}

// Buttons that were held down belong to the page behind it: let go of them.
void FurnaceGUI::arcShowDialog(const String& text, const std::vector<WarnChoice>& choices) {
  arcDialogText=text.empty()?" ":text;
  arcDialogChoices=choices;
  arcMenuChoice=0;
  arcClearMessage();
  releaseGamepad();
}

// --- drawing and buttons ------------------------------------------------------------

// As wide and tall as what's in it, in the middle of the page.
void FurnaceGUI::drawArcMenu(const ArcCanvas& c) {
  const ArcMenu menu=arcOpenMenu();
  arcMenuChoice=arcClamp(arcMenuChoice,(int)menu.choices.size()-1);

  // how large: the longest line, and room for everything below each other
  size_t columns=0;
  for (const String& i: menu.text) columns=MAX(columns,i.size());
  for (const ArcField& i: menu.choices) columns=MAX(columns,i.shown.size());
  const int width=((int)columns+3)*cell;
  const int barHeight=(menu.progress<0.0f)?0:textLineHeight;
  const int height=(int)menu.text.size()*textLineHeight+barHeight+(int)menu.choices.size()*choiceHeight+cell;
  // centered on the page, between the title and the hint
  const int x=(sideStripX*cell-width)/2+4, top=2*cell;
  int y=top+MAX(0,(hintY*cell-top-height)/2);

  arcDrawBox(c,x,y,width,height);
  y+=4;
  for (const String& i: menu.text) {
    c.text(x+cell,y,i.c_str(),arcColors.yellow);
    y+=textLineHeight;
  }
  // how far along it is, for what takes a while
  if (menu.progress>=0.0f) {
    const int barWidth=width-3*cell;
    c.box(x+cell,y,barWidth,cell-2,arcColors.back);
    c.box(x+cell,y,(int)(barWidth*menu.progress),cell-2,arcColors.green);
    y+=barHeight;
  }
  y+=4;
  // the choices, with the cursor on one of them
  for (size_t i=0; i<menu.choices.size(); i++) {
    c.value(x+cell,y,menu.choices[i].shown.c_str(),arcColors.text,(int)i==arcMenuChoice);
    y+=choiceHeight;
  }
  drawArcHint(c,menu.choices[arcMenuChoice].hint);
}

// Up and down move, B chooses, A does what the "go back" choice does.
void FurnaceGUI::arcPressInMenu(int button) {
  // the views in OTHER scroll instead
  if (arcShowsOther()) {
    arcPressInOther(button);
    return;
  }
  const ArcMenu menu=arcOpenMenu();
  const int last=(int)menu.choices.size()-1;
  switch (button) {
    case SDL_CONTROLLER_BUTTON_DPAD_UP:
    case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
      arcClearMessage();
      arcMenuChoice=arcClamp(arcMenuChoice+(button==SDL_CONTROLLER_BUTTON_DPAD_UP?-1:1),last);
      break;
    case ARC_A:
      if (menu.goBack>=0) menu.choices[menu.goBack].press();
      break;
    case ARC_B:
      menu.choices[arcClamp(arcMenuChoice,last)].press();
      break;
  }
}

// --- saving before closing ------------------------------------------------------------

// A new song or a backup has no file of its own yet; other formats can't be
// written back.
bool FurnaceGUI::arcSavesAsNewFile() {
  return arcOpenSongName().empty() || !arcEndsWith(curFileName,".fur");
}

// Only closes if saving worked.
void FurnaceGUI::arcSaveAndClose() {
  String path=curFileName;
  if (arcSavesAsNewFile()) {
    arcFileKind=ARC_FILES_SONGS;
    path=arcNewFilePath();
    // that name is taken: use the date and time instead of replacing a song
    if (fileExists(path.c_str())==1) {
      arcNewName="";
      path=arcNewFilePath();
    }
  }
  if (arcSaveTo(path)) quit=true;
}
