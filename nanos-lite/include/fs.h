#ifndef __FS_H__
#define __FS_H__

#include <common.h>

#ifndef SEEK_SET
enum {SEEK_SET, SEEK_CUR, SEEK_END};
#endif

int fs_open(const char *, int, int);
int fs_close(int);
void fs_reset(unsigned id);
size_t fs_read(int, void *, size_t);
size_t fs_write(int, const void *, size_t);
size_t fs_lseek(int, size_t, int);
size_t ramdisk_read(void *, size_t, size_t);
size_t ramdisk_write(const void *, size_t, size_t);
const char *fs_name(int fd);

#endif
