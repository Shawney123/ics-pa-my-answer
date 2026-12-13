#define SDL_malloc  malloc
#define SDL_free    free
#define SDL_realloc realloc

#define SDL_STBIMAGE_IMPLEMENTATION
#include "SDL_stbimage.h"

SDL_Surface* IMG_Load_RW(SDL_RWops *src, int freesrc) {
  if (!src) return NULL;
  SDL_Surface *s = NULL;
  int64_t pos = SDL_RWtell(src), end = SDL_RWsize(src);
  if (pos >= 0 && end > pos && end - pos <= INT32_MAX) {
    size_t n = end - pos;
    unsigned char *buf = malloc(n);
    if (buf && SDL_RWread(src, buf, 1, n) == n) s = STBIMG_LoadFromMemory(buf, n);
    free(buf);
  }
  if (freesrc) SDL_RWclose(src);
  return s;
}

SDL_Surface* IMG_Load(const char *filename) {
  return IMG_Load_RW(SDL_RWFromFile(filename, "rb"), 1);
}

int IMG_isPNG(SDL_RWops *src) {
  if (!src) return 0;
  char sig[8];
  int64_t pos = SDL_RWtell(src);
  if (pos < 0) return 0;
  size_t n = SDL_RWread(src, sig, 1, sizeof(sig));
  SDL_RWseek(src, pos, SEEK_SET);
  return n == sizeof(sig) && !memcmp(sig, "\x89PNG\r\n\x1a\n", 8);
}

SDL_Surface* IMG_LoadJPG_RW(SDL_RWops *src) {
  return IMG_Load_RW(src, 0);
}

char *IMG_GetError() {
  return "Navy does not support IMG_GetError()";
}
