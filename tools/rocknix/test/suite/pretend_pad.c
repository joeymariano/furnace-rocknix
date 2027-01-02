// pretend_pad.c - presses buttons in Furnace from outside, for the tests.
//
// Loaded into Furnace with LD_PRELOAD, so Furnace's own code knows nothing about it. Reads
// lines from the pipe in $PRETEND_PAD: "d 1" presses SDL's button number 1, "u 1" lets it
// go, "a 4 32767" moves axis 4 (L2 and R2 are axes), and "k 1073741882 1" presses a key.
//
// It also counts what Furnace has done, in the file $PRETEND_PAD.progress, so the tests know
// when a press has reached the screen.
#define _GNU_SOURCE
#include <SDL2/SDL.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <unistd.h>

// In the same order as in arcd.py, which makes the file.
typedef struct {
  volatile int presses; // how many were passed on
  volatile int pressFrame; // how many frames there were at the last one
  volatile int frames; // how many were drawn
} Progress;

static Progress unused;
static Progress* progress=&unused;

// Takes the place of SDL's own, which shows a finished frame.
void SDL_GL_SwapWindow(SDL_Window* window) {
  static void (*show)(SDL_Window*)=NULL;
  if (show==NULL) show=dlsym(RTLD_NEXT,"SDL_GL_SwapWindow");
  show(window);
  progress->frames++;
}

// One line from the pipe. Not with C's own file functions: closing Furnace would wait for
// those, and they wait for the next button.
static int read_line(int pipe, char* line, int size) {
  int length=0;
  while (length<size-1 && read(pipe,line+length,1)==1) {
    if (line[length]=='\n') {
      line[length]=0;
      return 1;
    }
    length++;
  }
  return 0;
}

// Turns every line into an event, as if SDL had seen it on a real gamepad.
static void* read_presses(void* nothing) {
  const int pipe=open(getenv("PRETEND_PAD"),O_RDONLY);
  char line[64], kind;
  while (read_line(pipe,line,sizeof(line))) {
    int which=0, value=0;
    if (sscanf(line,"%c %d %d",&kind,&which,&value)<2) break;
    SDL_Event event;
    SDL_zero(event);
    if (kind=='a') {
      event.type=SDL_CONTROLLERAXISMOTION;
      event.caxis.axis=which;
      event.caxis.value=value;
    } else if (kind=='k') {
      event.type=value?SDL_KEYDOWN:SDL_KEYUP;
      event.key.keysym.sym=which;
      event.key.state=value;
    } else {
      event.type=(kind=='d')?SDL_CONTROLLERBUTTONDOWN:SDL_CONTROLLERBUTTONUP;
      event.cbutton.button=which;
      event.cbutton.state=(kind=='d');
    }
    SDL_PushEvent(&event);
    progress->pressFrame=progress->frames;
    progress->presses++;
  }
  return NULL;
}

// Runs by itself when Furnace starts. Programs that Furnace starts don't get a pad.
__attribute__((constructor)) static void start(void) {
  if (getenv("PRETEND_PAD")==NULL) return;
  unsetenv("LD_PRELOAD");
  char path[1024];
  snprintf(path,sizeof(path),"%s.progress",getenv("PRETEND_PAD"));
  void* shared=mmap(NULL,sizeof(Progress),PROT_READ|PROT_WRITE,MAP_SHARED,open(path,O_RDWR),0);
  if (shared!=MAP_FAILED) progress=shared;
  pthread_t thread;
  pthread_create(&thread,NULL,read_presses,NULL);
}
