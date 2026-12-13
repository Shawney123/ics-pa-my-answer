#include <NDL.h>
#include <sdl-timer.h>
#include <stdio.h>

static struct timer {
  uint32_t start, interval;
  SDL_NewTimerCallback callback;
  void *param;
} timers[16];

SDL_TimerID SDL_AddTimer(uint32_t interval, SDL_NewTimerCallback callback, void *param) {
  for (int i = 0; i < 16; i++) {
    if (timers[i].callback) continue;
    timers[i] = (struct timer){NDL_GetTicks(), interval, callback, param};
    return &timers[i];
  }
  return NULL;
}

int SDL_RemoveTimer(SDL_TimerID id) {
  for (int i = 0; i < 16; i++) if (id == &timers[i] && timers[i].callback) {
    timers[i].callback = NULL;
    return 1;
  }
  return 0;
}

uint32_t SDL_GetTicks() {
  static int dispatching;
  uint32_t now = NDL_GetTicks();
  if (dispatching) return now;
  dispatching = 1;
  for (int i = 0; i < 16; i++) {
    struct timer *t = &timers[i];
    if (!t->callback || now - t->start < t->interval) continue;
    t->start = now;
    t->interval = t->callback(t->interval, t->param);
    if (!t->interval) t->callback = NULL;
  }
  dispatching = 0;
  return now;
}

void SDL_Delay(uint32_t ms) {
  uint32_t start = SDL_GetTicks();
  while (SDL_GetTicks() - start < ms) {}
}
