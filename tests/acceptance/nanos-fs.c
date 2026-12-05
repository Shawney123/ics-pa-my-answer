/* Real fs.c with a tiny public ramdisk; device/CPU/klib are fixture services. */
#include <common.h>
#include <unistd.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <fs.h>
#include "report.h"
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
    report_begin("ramdisk: /fixture-a=abcdefgh; /fixture-b=WXYZ; init_fs()", "初始化完成");
    init_fs();
    char data[32] = {0};
    report_begin("fs_open(\"/fixture-a\", 0, 0)", "有效文件描述符 >= 0");
    int fd = fs_open("/fixture-a", 0, 0);
    report_number("ACTUAL", fd);
    if (fd < 0) { report_event("FAIL", ""); return 1; }
#define READ(file, n, want, count) do { \
    EXPECT_EQ("fs_read(" #file ", data, " #n ")", fs_read(file, data, n), count); \
    expect_bytes("读取字节", data, want, count); \
} while (0)
#if defined(CASE_read)
    READ(fd, 3, "abc", 3);
    READ(fd, 2, "de", 2);
#elif defined(CASE_eof)
    READ(fd, sizeof(data), "abcdefgh", 8);
    EXPECT_EQ("文件尾 fs_read(fd, data, 1)", fs_read(fd, data, 1), 0);
#elif defined(CASE_seek)
    EXPECT_EQ("fs_lseek(fd, 2, SEEK_SET)", fs_lseek(fd, 2, SEEK_SET), 2);
    READ(fd, 1, "c", 1);
    EXPECT_EQ("fs_lseek(fd, 1, SEEK_CUR)", fs_lseek(fd, 1, SEEK_CUR), 4);
    READ(fd, 1, "e", 1);
    EXPECT_EQ("fs_lseek(fd, 0, SEEK_END)", fs_lseek(fd, 0, SEEK_END), 8);
    EXPECT_EQ("文件尾 fs_read(fd, data, 1)", fs_read(fd, data, 1), 0);
#elif defined(CASE_offsets)
    report_begin("fs_open(\"/fixture-b\", 0, 0)", "有效文件描述符 >= 0");
    int other = fs_open("/fixture-b", 0, 0);
    report_number("ACTUAL", other);
    if (other < 0) { report_event("FAIL", ""); return 1; }
    READ(fd, 2, "ab", 2);
    READ(other, 2, "WX", 2);
    READ(fd, 2, "cd", 2);
    EXPECT_EQ("fs_close(fd)", fs_close(fd), 0);
    report_begin("重新 fs_open(\"/fixture-a\", 0, 0)", "偏移重置到 0");
    fd = fs_open("/fixture-a", 0, 0);
    READ(fd, 1, "a", 1);
#elif defined(CASE_write)
    EXPECT_EQ("fs_write(fd, \"XY\", 2)", fs_write(fd, "XY", 2), 2);
    EXPECT_EQ("fs_lseek(fd, 0, SEEK_SET)", fs_lseek(fd, 0, SEEK_SET), 0);
    READ(fd, 4, "XYcd", 4);
#endif
    puts("ACCEPTANCE_OK");
    return 0;
}
