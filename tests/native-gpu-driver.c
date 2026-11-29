/* Test the provided native backend without starting SDL or opening a window. */
#include <am.h>
#include <SDL.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static SDL_Window *window = (SDL_Window *)(uintptr_t)1;
static SDL_Surface backing, target, tile;
static int copies, presents, freed;

int SDL_Init(Uint32 flags) {
  assert(flags & SDL_INIT_VIDEO);
  return 0;
}
SDL_Window *SDL_CreateWindow(const char *title, int x, int y, int w, int h, Uint32 flags) {
  assert(title && w > 0 && h > 0);
  assert(!(flags & SDL_WINDOW_OPENGL));
  return getenv("GPU_TEST_WINDOW_FAIL") ? NULL : window;
}
const char *SDL_GetError(void) { return "test window unavailable"; }
SDL_Surface *SDL_CreateRGBSurface(Uint32 flags, int w, int h, int depth,
                                  Uint32 r, Uint32 g, Uint32 b, Uint32 a) {
  assert(w > 0 && h > 0 && depth == 32);
  return &backing;
}
SDL_Surface *SDL_CreateRGBSurfaceFrom(void *pixels, int w, int h, int depth, int pitch,
                                      Uint32 r, Uint32 g, Uint32 b, Uint32 a) {
  assert(pixels && w == 2 && h == 1 && depth == 32 && pitch == 8);
  return &tile;
}
SDL_Surface *SDL_GetWindowSurface(SDL_Window *w) {
  assert(w == window);
  return &target;
}
int SDL_UpperBlit(SDL_Surface *src, const SDL_Rect *sr, SDL_Surface *dst, SDL_Rect *dr) {
  assert(src == &tile && dst == &backing && dr && dr->x == 3 && dr->y == 4);
  ++copies;
  return 0;
}
int SDL_UpperBlitScaled(SDL_Surface *src, const SDL_Rect *sr, SDL_Surface *dst, SDL_Rect *dr) {
  assert(src == &backing && dst == &target);
  return 0;
}
int SDL_UpdateWindowSurface(SDL_Window *w) {
  assert(w == window);
  ++presents;
  return 0;
}
void SDL_FreeSurface(SDL_Surface *s) { assert(s == &tile); ++freed; }
SDL_TimerID SDL_AddTimer(Uint32 interval, SDL_TimerCallback callback, void *param) {
  assert(!"native video must not render in a timer callback");
  return 0;
}

void __am_gpu_init(void);
void __am_gpu_fbdraw(AM_GPU_FBDRAW_T *ctl);

int main(void) {
  __am_gpu_init();
  uint32_t pixels[2] = {0x112233, 0x445566};
  AM_GPU_FBDRAW_T ctl = {.x = 3, .y = 4, .w = 2, .h = 1, .pixels = pixels, .sync = false};
  __am_gpu_fbdraw(&ctl);
  assert(copies == 1 && freed == 1 && presents == 0);
  ctl = (AM_GPU_FBDRAW_T){.sync = true};
  __am_gpu_fbdraw(&ctl);
  assert(copies == 1 && presents == 1);
  ctl = (AM_GPU_FBDRAW_T){.x = 3, .y = 4, .w = 2, .h = 1, .pixels = pixels, .sync = true};
  __am_gpu_fbdraw(&ctl);
  assert(copies == 2 && freed == 2 && presents == 2);
  puts("NATIVE_GPU_SYNC_OK");
  return 0;
}
