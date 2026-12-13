#include <NDL.h>
#include <SDL.h>
#include <string.h>

#define keyname(k) #k,

static const char *keyname[] = {
  "NONE",
  _KEYS(keyname)
};

static uint8_t state[sizeof(keyname) / sizeof(*keyname)];
static SDL_Event queue[64];
static int count;

int SDL_PushEvent(SDL_Event *ev) {
  if (!ev || count == 64) return -1;
  queue[count++] = *ev;
  return 0;
}

int SDL_PollEvent(SDL_Event *ev) {
  if (!count) {
    char line[64];
    if (!NDL_PollEvent(line, sizeof(line)) || strncmp(line, "kd ", 3) && strncmp(line, "ku ", 3)) return 0;
    line[strcspn(line, "\n")] = 0;
    for (int i = 1; i < sizeof(state); i++) {
      if (strcmp(line + 3, keyname[i])) continue;
      SDL_Event key = {.key = {line[1] == 'd' ? SDL_KEYDOWN : SDL_KEYUP, {i}}};
      SDL_PushEvent(&key);
      break;
    }
  }
  if (!count) return 0;
  if (ev) SDL_PeepEvents(ev, 1, SDL_GETEVENT, ~0u);
  return 1;
}

int SDL_WaitEvent(SDL_Event *event) {
  while (!SDL_PollEvent(event)) {}
  return 1;
}

int SDL_PeepEvents(SDL_Event *ev, int numevents, int action, uint32_t mask) {
  int n = 0;
  if (action == SDL_ADDEVENT) {
    while (n < numevents && !SDL_PushEvent(&ev[n])) n++;
    return n;
  }
  for (int i = 0; i < count && n < numevents; ) {
    SDL_Event e = queue[i];
    if (e.type >= 32 || !(mask & SDL_EVENTMASK(e.type))) { i++; continue; }
    ev[n++] = e;
    if (action == SDL_PEEKEVENT) { i++; continue; }
    if (e.type <= SDL_KEYUP && e.key.keysym.sym < sizeof(state))
      state[e.key.keysym.sym] = e.type == SDL_KEYDOWN;
    count--;
    memmove(queue + i, queue + i + 1, (count - i) * sizeof(e));
  }
  return n;
}

uint8_t* SDL_GetKeyState(int *numkeys) {
  if (numkeys) *numkeys = sizeof(state);
  return state;
}
