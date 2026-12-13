#include <fs.h>
#ifdef HAS_VME
#include <proc.h>
#endif

typedef size_t (*ReadFn) (void *buf, size_t offset, size_t len);
typedef size_t (*WriteFn) (const void *buf, size_t offset, size_t len);

typedef struct {
  char *name;
  size_t size;
  size_t disk_offset;
  ReadFn read;
  WriteFn write;
} Finfo;

enum {FD_STDIN, FD_STDOUT, FD_STDERR, FD_FB};
size_t serial_write(const void *, size_t, size_t);
size_t events_read(void *, size_t, size_t);
size_t dispinfo_read(void *, size_t, size_t);
size_t fb_write(const void *, size_t, size_t);

size_t invalid_read(void *buf, size_t offset, size_t len) {
  panic("should not reach here");
  return 0;
}

size_t invalid_write(const void *buf, size_t offset, size_t len) {
  panic("should not reach here");
  return 0;
}

/* This is the information about all files in disk. */
static Finfo file_table[] __attribute__((used)) = {
  [FD_STDIN]  = {"stdin", 0, 0, invalid_read, invalid_write},
  [FD_STDOUT] = {"stdout", 0, 0, invalid_read, serial_write},
  [FD_STDERR] = {"stderr", 0, 0, invalid_read, serial_write},
  [FD_FB] = {"/dev/fb", 0, 0, invalid_read, fb_write},
  {"/dev/events", 0, 0, events_read, invalid_write},
  {"/proc/dispinfo", 0, 0, dispinfo_read, invalid_write},
#include "files.h"
};

typedef struct { Finfo *file; size_t offset; } OpenFile;
static OpenFile tables[4][64];
#ifdef HAS_VME
#define opened tables[current ? current->id : 0]
#else
#define opened tables[0]
#endif

void fs_reset(unsigned id) {
  memset(tables[id], 0, sizeof(tables[id]));
  for (int i = 0; i <= FD_STDERR; i++) tables[id][i].file = &file_table[i];
}

void init_fs(void) {
  AM_GPU_CONFIG_T cfg = io_read(AM_GPU_CONFIG);
  file_table[FD_FB].size = cfg.width * cfg.height * 4;
  for (int i = 0; i < LENGTH(tables); i++) fs_reset(i);
}

static OpenFile *lookup(int fd) {
  return (unsigned)fd < LENGTH(opened) && opened[fd].file ? &opened[fd] : NULL;
}

const char *fs_name(int fd) {
  OpenFile *f = lookup(fd);
  return f ? f->file->name : "?";
}

int fs_open(const char *name, int flags, int mode) {
  for (int i = 0; i < LENGTH(file_table); i++) {
    if (strcmp(file_table[i].name, name)) continue;
    for (int fd = 3; fd < LENGTH(opened); fd++) {
      if (opened[fd].file) continue;
      opened[fd] = (OpenFile){&file_table[i], 0};
      return fd;
    }
  }
  return -1;
}

int fs_close(int fd) {
  if (!lookup(fd)) return -1;
  if (fd >= 3) opened[fd].file = NULL;
  return 0;
}

size_t fs_lseek(int fd, size_t off, int whence) {
  OpenFile *f = lookup(fd);
  if (!f) return -1;
  size_t base;
  switch (whence) {
    case SEEK_SET: base = 0; break;
    case SEEK_CUR: base = f->offset; break;
    case SEEK_END: base = f->file->size; break;
    default: return -1;
  }
  if (base + off > f->file->size) return -1;
  return f->offset = base + off;
}

size_t fs_read(int fd, void *buf, size_t len) {
  OpenFile *f = lookup(fd);
  if (!f) return -1;
  Finfo *file = f->file;
  if (file->read) {
    size_t n = file->read(buf, f->offset, len);
    if (n <= len) f->offset += n;
    return n;
  }
  if (len > file->size - f->offset) len = file->size - f->offset;
  size_t n = ramdisk_read(buf, file->disk_offset + f->offset, len);
  f->offset += n;
  return n;
}

size_t fs_write(int fd, const void *buf, size_t len) {
  OpenFile *f = lookup(fd);
  if (!f) return -1;
  Finfo *file = f->file;
  if (file->write && !file->size) return file->write(buf, f->offset, len);
  if (len > file->size - f->offset) len = file->size - f->offset;
  size_t n = file->write ? file->write(buf, f->offset, len) :
      ramdisk_write(buf, file->disk_offset + f->offset, len);
  if (n <= len) f->offset += n;
  return n;
}
