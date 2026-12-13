#include <am.h>
#include <SDL.h>
#include <fenv.h>
#include <stdio.h>
#include <stdlib.h>

//#define MODE_800x600
#define WINDOW_W 800
#define WINDOW_H 600
#ifdef MODE_800x600
const int disp_w = WINDOW_W, disp_h = WINDOW_H;
#else
const int disp_w = 400, disp_h = 300;
#endif

#define RMASK 0x00ff0000
#define GMASK 0x0000ff00
#define BMASK 0x000000ff
#define AMASK 0x00000000

static SDL_Window* window = NULL;
static SDL_Surface* surface = NULL;

static void sdl_fail(const char* operation) {
    fprintf(stderr, "native GPU: %s failed: %s\n", operation, SDL_GetError());
    abort();
}

static void present() {
    // Window surfaces must be accessed on the video thread, not an SDL timer.
    SDL_Surface* target = SDL_GetWindowSurface(window);
    if (target == NULL) sdl_fail("SDL_GetWindowSurface");
    if (SDL_BlitScaled(surface, NULL, target, NULL) < 0)
        sdl_fail("SDL_BlitScaled");
    if (SDL_UpdateWindowSurface(window) < 0)
        sdl_fail("SDL_UpdateWindowSurface");
}

void __am_gpu_init() {
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) < 0) sdl_fail("SDL_Init");
    // This backend uses software surfaces, not an OpenGL context.
    window = SDL_CreateWindow("Native Application", SDL_WINDOWPOS_UNDEFINED,
                              SDL_WINDOWPOS_UNDEFINED, WINDOW_W, WINDOW_H, 0);
    if (window == NULL) sdl_fail("SDL_CreateWindow");
    surface = SDL_CreateRGBSurface(SDL_SWSURFACE, disp_w, disp_h, 32, RMASK,
                                   GMASK, BMASK, AMASK);
    if (surface == NULL) sdl_fail("SDL_CreateRGBSurface");
}

void __am_gpu_config(AM_GPU_CONFIG_T* cfg) {
    *cfg = (AM_GPU_CONFIG_T){.present = true,
                             .has_accel = false,
                             .width = disp_w,
                             .height = disp_h,
                             .vmemsz = 0};
}

void __am_gpu_status(AM_GPU_STATUS_T* stat) { stat->ready = true; }

void __am_gpu_fbdraw(AM_GPU_FBDRAW_T* ctl) {
    int x = ctl->x, y = ctl->y, w = ctl->w, h = ctl->h;
    if (w > 0 && h > 0) {
        feclearexcept(FE_ALL_EXCEPT);
        SDL_Surface* s = SDL_CreateRGBSurfaceFrom(ctl->pixels, w, h, 32,
                                                  w * sizeof(uint32_t), RMASK,
                                                  GMASK, BMASK, AMASK);
        if (s == NULL) sdl_fail("SDL_CreateRGBSurfaceFrom");
        SDL_Rect rect = {.x = x, .y = y};
        if (SDL_BlitSurface(s, NULL, surface, &rect) < 0)
            sdl_fail("SDL_BlitSurface");
        SDL_FreeSurface(s);
    }
    // AM clients may submit a frame with a zero-sized, sync-only write.
    if (ctl->sync) present();
}
