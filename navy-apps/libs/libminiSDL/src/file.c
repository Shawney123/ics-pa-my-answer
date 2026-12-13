#include <sdl-file.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

static int64_t rw_seek(SDL_RWops *f, int64_t off, int whence) {
  if (f->fp) {
    if (off < LONG_MIN || off > LONG_MAX || fseek(f->fp, off, whence)) return -1;
    return ftell(f->fp);
  }
  int64_t base;
  switch (whence) {
    case SEEK_SET: base = 0; break;
    case SEEK_CUR: base = f->mem.pos; break;
    case SEEK_END: base = f->mem.size; break;
    default: return -1;
  }
  if (off < -base || off > f->mem.size - base) return -1;
  return f->mem.pos = base + off;
}

static int64_t rw_size(SDL_RWops *f) {
  if (!f->fp) return f->mem.size;
  long pos = ftell(f->fp);
  if (pos < 0) return -1;
  int64_t end = rw_seek(f, 0, SEEK_END);
  return rw_seek(f, pos, SEEK_SET) < 0 ? -1 : end;
}

static size_t transfer(SDL_RWops *f, void *buf, size_t sz, size_t n, int write) {
  if (!sz) return 0;
  size_t avail = (f->mem.size - f->mem.pos) / sz;
  if (n > avail) n = avail;
  char *p = (char *)f->mem.base + f->mem.pos;
  if (write) memcpy(p, buf, sz * n);
  else memcpy(buf, p, sz * n);
  f->mem.pos += sz * n;
  return n;
}

static size_t rw_read(SDL_RWops *f, void *buf, size_t sz, size_t n) {
  return f->fp ? fread(buf, sz, n, f->fp) : transfer(f, buf, sz, n, 0);
}

static size_t rw_write(SDL_RWops *f, const void *buf, size_t sz, size_t n) {
  return f->fp ? fwrite(buf, sz, n, f->fp) : transfer(f, (void *)buf, sz, n, 1);
}

static int rw_close(SDL_RWops *f) {
  int ret = f->fp ? fclose(f->fp) : 0;
  free(f);
  return ret;
}

static SDL_RWops *new_stream(void) {
  SDL_RWops *f = malloc(sizeof(*f));
  if (f) *f = (SDL_RWops){rw_size, rw_seek, rw_read, rw_write, rw_close, RW_TYPE_FILE};
  return f;
}

SDL_RWops* SDL_RWFromFile(const char *filename, const char *mode) {
  SDL_RWops *f = new_stream();
  if (f && !(f->fp = fopen(filename, mode))) { free(f); return NULL; }
  return f;
}

SDL_RWops* SDL_RWFromMem(void *mem, int size) {
  if (!mem || size < 0) return NULL;
  SDL_RWops *f = new_stream();
  if (!f) return NULL;
  f->type = RW_TYPE_MEM;
  f->mem.base = mem;
  f->mem.size = size;
  return f;
}
