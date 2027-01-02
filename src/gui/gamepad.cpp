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

// Buttons for the ARC-D pages (arcTracker.cpp), modelled on GENMDDJ: the
// button that's already held decides what the next one does.
// All controls: tools/rocknix/genmddj-controls.md. The HELP page (arcTools.cpp)
// and the pages' bottom lines name them too: change them together.

#include "arcTracker.h"
#include "../ta-log.h"
#include "imgui_impl_sdl2.h"
#include "imgui_internal.h"

// The key repeat on the OPTIONS page is in frames, as in GENMDDJ.
static Uint32 framesToMs(int frames) {
  return frames*1000/60;
}

static const int triggerPressedAt=16384; // L2 and R2 report 0 to 32767

// The four directions, which repeat while they're held.
static bool isDpad(int button) {
  return button>=SDL_CONTROLLER_BUTTON_DPAD_UP && button<=SDL_CONTROLLER_BUTTON_DPAD_RIGHT;
}

// Furnace itself has no gamepad support, so this turns on SDL's.
void FurnaceGUI::initGamepad() {
  if (!arcTracker) return;
  // pads that are already connected are announced as added, too
  if (SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER)!=0) {
    logW("could not initialize gamepad support! %s",SDL_GetError());
  }
}

// Every event that SDL has for us, before Furnace looks at it.
void FurnaceGUI::processGamepadEvent(const SDL_Event& ev) {
  if (!arcTracker) return;
  switch (ev.type) {
    case SDL_CONTROLLERDEVICEADDED:
      // a pad only sends events once opened
      if (SDL_GameControllerOpen(ev.cdevice.which)==NULL) {
        logW("could not open gamepad! %s",SDL_GetError());
      }
      // dialogs: listen to every pad, not only the first one found
      ImGui_ImplSDL2_SetGamepadMode(ImGui_ImplSDL2_GamepadMode_AutoAll);
      break;
    case SDL_CONTROLLERDEVICEREMOVED:
      SDL_GameControllerClose(SDL_GameControllerFromInstanceID(ev.cdevice.which));
      releaseGamepad();
      break;
    case SDL_CONTROLLERBUTTONDOWN:
      gamepadHeld[ev.cbutton.button]=true;
      gamepadPressedAt=SDL_GetTicks();
      gamepadPress(ev.cbutton.button);
      break;
    case SDL_CONTROLLERBUTTONUP:
      gamepadHeld[ev.cbutton.button]=false;
      if (ev.cbutton.button==gamepadRepeatButton) gamepadRepeatButton=SDL_CONTROLLER_BUTTON_INVALID;
      if (ev.cbutton.button==ARC_B) gamepadReleaseB();
      if (ev.cbutton.button==ARC_C) gamepadReleaseC();
      if (ev.cbutton.button==ARC_START && arcSamplePlaying) arcStopNote();
      break;
    case SDL_CONTROLLERAXISMOTION:
      if (ev.caxis.axis==SDL_CONTROLLER_AXIS_TRIGGERLEFT) {
        gamepadTrigger(gamepadL2Held,ev.caxis.value,GUI_ACTION_UNDO);
      } else if (ev.caxis.axis==SDL_CONTROLLER_AXIS_TRIGGERRIGHT) {
        gamepadTrigger(gamepadR2Held,ev.caxis.value,GUI_ACTION_REDO);
      }
      break;
    case SDL_KEYDOWN:
      // the ARC-D's F button (beside the volume): ROCKNIX sends it as a key
      if (ev.key.keysym.sym==SDLK_F1 && !ev.key.repeat) arcToggleCloseMenu();
      break;
    case SDL_WINDOWEVENT:
      // the release would go to another window: don't leave buttons stuck
      if (ev.window.event==SDL_WINDOWEVENT_FOCUS_LOST) releaseGamepad();
      break;
  }
}

// Stops what B was playing. In a block, this is where B copies: before, the D-pad could
// still have changed what's marked instead. Adding an effect column waits for the same reason.
void FurnaceGUI::gamepadReleaseB() {
  arcStopNote();
  if (arcBlock && arcBlockCopies) arcCopy(false);
  if (arcEffectDue) arcAddEffect();
  arcBlockHeld=false;
  arcBlockCopies=false;
}

// C twice, with nothing else in between, pastes. Using C to change pages or
// to play doesn't count.
void FurnaceGUI::gamepadReleaseC() {
  if (!gamepadCAlone || !arcHasGamepad() || arcMenuIsOpen()) return;
  const Uint32 now=SDL_GetTicks();
  if (gamepadCTapAt!=0 && now-gamepadCTapAt<arcDoubleTapTime) {
    gamepadCTapAt=0;
    arcPaste();
  } else {
    gamepadCTapAt=now;
  }
}

// As if every button was let go.
void FurnaceGUI::releaseGamepad() {
  arcEffectDue=false;
  memset(gamepadHeld,0,sizeof(gamepadHeld));
  gamepadL2Held=false;
  gamepadR2Held=false;
  gamepadCAlone=false;
  gamepadRepeatButton=SDL_CONTROLLER_BUTTON_INVALID;
  arcBlockHeld=false;
  arcBlockCopies=false;
  arcStopNote();
}

// L2 and R2 are like levers: they count as pressed from halfway.
void FurnaceGUI::gamepadTrigger(bool& held, int value, int action) {
  if (arcMenuIsOpen() || arcIsBackingUp()) return;
  const bool pressed=(value>=triggerPressedAt);
  if (pressed && !held && arcHasGamepad()) {
    // elsewhere it would undo the last note, out of sight
    if (arcPageSpec(arcPage).hasUndo) {
      arcClearMessage();
      arcLeaveSampleTool(); // the sample may get another length
      doAction(action);
    } else {
      arcSay("NO UNDO ON THIS PAGE");
    }
  }
  held=pressed;
}

// Once per frame, before ImGui starts drawing.
void FurnaceGUI::updateGamepad() {
  if (!arcTracker) return;

  // dialogs and the file browser are ImGui's: there, the D-pad moves, B presses
  // and A goes back
  ImGuiIO& io=ImGui::GetIO();
  io.ConfigNavSwapGamepadButtons=true; // ImGui presses with SDL's A, which is A here too
  io.ConfigNavCursorVisibleAlways=!arcHasGamepad(); // B works on the first press
  if (arcHasGamepad()) {
    io.ConfigFlags&=~ImGuiConfigFlags_NavEnableGamepad;
  } else {
    io.ConfigFlags|=ImGuiConfigFlags_NavEnableGamepad;
  }

  if (gamepadRepeatButton==SDL_CONTROLLER_BUTTON_INVALID) return;
  WAKE_UP; // no power-saving sleep while waiting for the next repeat
  if (!SDL_TICKS_PASSED(SDL_GetTicks(),gamepadRepeatAt)) return;
  gamepadRepeatAt=SDL_GetTicks()+framesToMs(arcKeyRepeat);
  gamepadDpad(gamepadRepeatButton);
}

// One of Furnace's own pop-ups. The ARC-D pages replace most of them.
bool FurnaceGUI::dialogIsOpen() {
  return ImGui::IsPopupOpen((const char*)NULL,ImGuiPopupFlags_AnyPopup);
}

// Whether the ARC-D pages are on screen, with nothing on top of them.
bool FurnaceGUI::arcHasGamepad() {
  return arcTracker && !dialogIsOpen() && !newFilePicker->isOpened();
}

// What a button does depends on the ones that are already held.
void FurnaceGUI::gamepadPress(int button) {
  // Select and L1 start ROCKNIX's own shortcuts (volume, quit...)
  if (gamepadHeld[ARC_SELECT] || gamepadHeld[ARC_L1]) return;
  if (!arcHasGamepad() || arcIsBackingUp()) return;
  // an open menu gets all buttons
  if (arcMenuIsOpen()) {
    arcPressInMenu(button);
    return;
  }

  // C by itself, tapped twice, does something of its own: anything else in between and
  // it does not count
  gamepadCAlone=(button==ARC_C && !gamepadHeld[ARC_A] && !gamepadHeld[ARC_B] && !arcBlock);
  if (button!=ARC_C) gamepadCTapAt=0;

  // the D-pad starts repeating when it stays down
  if (isDpad(button)) {
    gamepadRepeatButton=button;
    gamepadRepeatAt=SDL_GetTicks()+framesToMs(arcKeyDelay);
    gamepadDpad(button);
    return;
  }

  // while something is marked, or a sample tool is picked, some buttons mean something
  // else
  if (arcSampleTool>=0 && gamepadPressInSampleTool(button)) return;
  if (arcBlock && gamepadPressInBlock(button)) return;

  switch (button) {
    case ARC_START:
      if (arcPage==ARC_PAGE_SONG && gamepadHeld[ARC_A]) {
        arcTakeOutOfSong();
      } else if (arcPage==ARC_PAGE_SONG && gamepadHeld[ARC_C]) {
        arcInsertInSong();
      } else {
        arcPlayOrStop();
      }
      break;
    case ARC_A:
      if (gamepadHeld[ARC_B]) arcCopy(false);
      break;
    case ARC_B:
      if (gamepadHeld[ARC_C]) {
        arcPlayFromCursor();
      } else if (gamepadHeld[ARC_A]) {
        arcStartBlock();
      } else {
        arcInsertOrPick();
      }
      break;
    case ARC_C:
      if (gamepadHeld[ARC_B]) arcCut();
      break;
    // what can be heard
    case ARC_X:
      e->toggleMute(cursor.xCoarse);
      break;
    case ARC_Y:
      e->toggleSolo(cursor.xCoarse);
      break;
    case ARC_Z:
      e->unmuteAll();
      break;
  }
}

// While a block is being marked, these three finish it. Only B with A still held from
// starting it makes it larger, until the D-pad has stretched it.
bool FurnaceGUI::gamepadPressInBlock(int button) {
  const bool isName=(arcEditedText()!=NULL);
  switch (button) {
    case ARC_B:
      if (gamepadHeld[ARC_A] && arcBlockGrows>0) {
        arcGrowBlock();
      } else if (!isName) {
        // copies when it's let go, unless the D-pad changes what's marked first
        arcBlockHeld=true;
        arcBlockCopies=true;
      }
      return true;
    case ARC_A:
      if (isName) {
        arcDeleteText();
      } else if (arcPage!=ARC_PAGE_SONG) { // there, A is held for A + Start
        arcCopy(true);
      }
      return true;
    case ARC_C:
      // B + C deletes letters, marked or not
      if (isName && gamepadHeld[ARC_B]) arcDeleteText();
      arcBlock=false;
      return true;
  }
  return false;
}

// While the start and end for a sample tool are being set. A is only held, to go farther.
bool FurnaceGUI::gamepadPressInSampleTool(int button) {
  switch (button) {
    case ARC_B: arcSetSamplePlace(); return true;
    case ARC_C: arcLeaveSampleTool(); return true;
    case ARC_START: arcPlaySample(); return true;
    case ARC_A: return true;
  }
  return false;
}

// Once for a tap, and again and again while it's held.
void FurnaceGUI::gamepadDpad(int button) {
  if (!arcHasGamepad()) return;

  int x=0, y=0; // down and right are positive
  switch (button) {
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT: x=-1; break;
    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: x=1; break;
    case SDL_CONTROLLER_BUTTON_DPAD_UP: y=-1; break;
    case SDL_CONTROLLER_BUTTON_DPAD_DOWN: y=1; break;
  }

  if (arcSampleTool>=0) {
    arcMoveOnWaveform(x);
  } else if (arcBlock && arcBlockHeld) {
    arcChangeBlock(x,-y); // up is more
  } else if (arcBlock) {
    arcMove(x,y);
  } else if (gamepadHeld[ARC_B]) {
    arcChange(x,-y); // up is more
  } else if (gamepadHeld[ARC_C]) {
    arcChangePage(x,y);
  } else if (gamepadHeld[ARC_A]) {
    arcFlip(x,y);
  } else {
    arcMove(x,y);
  }
}
