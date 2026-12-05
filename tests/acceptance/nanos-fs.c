/* Real fs.c with a tiny public ramdisk; device/CPU/klib are fixture services. */
#include <common.h>
#include <unistd.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <fs.h>
int fs_open(const char*, int, int);
size_t fs_read(int, void*, size_t);
size_t fs_write(int, const void*, size_t);
size_t fs_lseek(int, size_t, int);
int fs_close(int);
static unsigned char fixture_disk[] = "abcdefghWXYZ";
void putch(char c) { write(1, &c, 1); }
void halt(int status) { _exit(status); }
size_t ramdisk_read(void* buf, size_t offset, size_t len) {
    assert(offset <= 12 && len <= 12 - offset);
    memcpy(buf, fixture_disk + offset, len);
    return len;
}
size_t ramdisk_write(const void* buf, size_t offset, size_t len) {
    assert(offset <= 12 && len <= 12 - offset);
    memcpy(fixture_disk + offset, buf, len);
    return len;
}
size_t get_ramdisk_size(void) { return 12; }
size_t serial_write(const void* buf, size_t offset, size_t len) { return len; }
size_t events_read(void* buf, size_t offset, size_t len) { return 0; }
size_t dispinfo_read(void* buf, size_t offset, size_t len) { return 0; }
size_t fb_write(const void* buf, size_t offset, size_t len) { return len; }
void ioe_read(int reg, void* buf) {
    assert(reg == AM_GPU_CONFIG);
    *(AM_GPU_CONFIG_T*)buf =
        (AM_GPU_CONFIG_T){.present = true, .width = 16, .height = 16};
}
#include "student-fs.c"
int main(void) {
    init_fs();
    char data[32] = {0};
    int fd = fs_open("/fixture-a", 0, 0);
    assert(fd >= 0);
#if defined(CASE_read)
    assert(fs_read(fd, data, 3) == 3 && !memcmp(data, "abc", 3));
    assert(fs_read(fd, data, 2) == 2 && !memcmp(data, "de", 2));
#elif defined(CASE_eof)
    assert(fs_read(fd, data, sizeof(data)) == 8 &&
           !memcmp(data, "abcdefgh", 8));
    assert(fs_read(fd, data, 1) == 0);
#elif defined(CASE_seek)
    assert(fs_lseek(fd, 2, SEEK_SET) == 2);
    assert(fs_read(fd, data, 1) == 1 && data[0] == 'c');
    assert(fs_lseek(fd, 1, SEEK_CUR) == 4);
    assert(fs_read(fd, data, 1) == 1 && data[0] == 'e');
    assert(fs_lseek(fd, 0, SEEK_END) == 8 && fs_read(fd, data, 1) == 0);
#elif defined(CASE_offsets)
    int other = fs_open("/fixture-b", 0, 0);
    assert(other >= 0);
    assert(fs_read(fd, data, 2) == 2 && !memcmp(data, "ab", 2));
    assert(fs_read(other, data, 2) == 2 && !memcmp(data, "WX", 2));
    assert(fs_read(fd, data, 2) == 2 && !memcmp(data, "cd", 2));
    assert(fs_close(fd) == 0);
    fd = fs_open("/fixture-a", 0, 0);
    assert(fs_read(fd, data, 1) == 1 && data[0] == 'a');
#elif defined(CASE_write)
    assert(fs_write(fd, "XY", 2) == 2);
    fs_lseek(fd, 0, SEEK_SET);
    assert(fs_read(fd, data, 4) == 4 && !memcmp(data, "XYcd", 4));
#endif
    puts("ACCEPTANCE_OK");
    return 0;
}
