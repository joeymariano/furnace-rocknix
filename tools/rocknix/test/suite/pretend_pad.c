// pretend_pad.c - presses buttons in Furnace from outside, for the tests.
//
// Loaded into Furnace with LD_PRELOAD, so Furnace's own code knows nothing about it. Reads
// lines from the pipe in $PRETEND_PAD: "d 1" presses SDL's button number 1, "u 1" lets it
// go, and "a 4 32767" moves axis 4 (L2 and R2 are axes).
#include <SDL2/SDL.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

// Turns every line into an event, as if SDL had seen it on a real gamepad.
static void* read_presses(void* unused) {
  FILE* pipe=fopen(getenv("PRETEND_PAD"),"r");
  char kind;
  int which, value;
  while (pipe!=NULL && fscanf(pipe," %c %d",&kind,&which)==2) {
    SDL_Event event;
    SDL_zero(event);
    if (kind=='a') {
      if (fscanf(pipe,"%d",&value)!=1) break;
      event.type=SDL_CONTROLLERAXISMOTION;
      event.caxis.axis=which;
      event.caxis.value=value;
    } else {
      event.type=(kind=='d')?SDL_CONTROLLERBUTTONDOWN:SDL_CONTROLLERBUTTONUP;
      event.cbutton.button=which;
      event.cbutton.state=(kind=='d');
    }
    SDL_PushEvent(&event);
  }
  return NULL;
}

// Runs by itself when Furnace starts. Programs that Furnace starts don't get a pad.
__attribute__((constructor)) static void start(void) {
  if (getenv("PRETEND_PAD")==NULL) return;
  unsetenv("LD_PRELOAD");
  pthread_t thread;
  pthread_create(&thread,NULL,read_presses,NULL);
}
