/* Each binary calls only the selected student function and its dependencies. */
#include <klib.h>
#include <unistd.h>
#include "report.h"
void putch(char ch) { (void)write(1, &ch, 1); }
void halt(int code) { _exit(code); }
#define COPY(input, call, target, want, size) do { \
    report_begin(input, "返回目标指针，并产生指定字节"); \
    report_bytes("EXPECTED", want, size); \
    void *result = (call); \
    report_equal(result == (target), 1); \
    expect_bytes(input " → 目标字节（十六进制）", target, want, size); \
} while (0)
int main(void) {
    char a[64] = {0};
#if defined(CASE_strlen)
    EXPECT_EQ("strlen(\"\")", strlen(""), 0);
    EXPECT_EQ("strlen(\"ics\")", strlen("ics"), 3);
#elif defined(CASE_strcpy)
    COPY("strcpy(a, \"abc\")", strcpy(a, "abc"), a, "abc\0", 4);
#elif defined(CASE_strncpy)
    a[4] = 'Z';
    COPY("a[4]='Z'; strncpy(a, \"x\", 4)", strncpy(a, "x", 4), a, "x\0\0\0Z", 5);
    COPY("strncpy(a, \"abcd\", 2)", strncpy(a, "abcd", 2), a, "ab\0", 3);
#elif defined(CASE_strcat)
    a[0] = 'a';
    COPY("a=\"a\"; strcat(a, \"bc\")", strcat(a, "bc"), a, "abc\0", 4);
#elif defined(CASE_strcmp)
    EXPECT_EQ("strcmp(\"abc\", \"abc\")", strcmp("abc", "abc"), 0);
    EXPECT_TRUE("strcmp(\"a\", \"b\") < 0", strcmp("a", "b") < 0);
    EXPECT_TRUE("strcmp(\"ab\", \"a\") > 0", strcmp("ab", "a") > 0);
    EXPECT_TRUE("strcmp(\"\\xff\", \"\\x7f\") > 0", strcmp("\xff", "\x7f") > 0);
#elif defined(CASE_strncmp)
    EXPECT_EQ("strncmp(\"abc\", \"abd\", 2)", strncmp("abc", "abd", 2), 0);
    EXPECT_TRUE("strncmp(\"abc\", \"abd\", 3) < 0", strncmp("abc", "abd", 3) < 0);
    EXPECT_EQ("strncmp(\"x\", \"y\", 0)", strncmp("x", "y", 0), 0);
#elif defined(CASE_memset)
    a[5] = 'Z';
    COPY("a[5]='Z'; memset(a, 0x178, 5)", memset(a, 0x178, 5), a, "xxxxxZ", 6);
    COPY("memset(a, 0, 0)", memset(a, 0, 0), a, "x", 1);
#elif defined(CASE_memcpy)
    a[6] = 'Z';
    COPY("a[6]='Z'; memcpy(a, \"abcdef\", 6)", memcpy(a, "abcdef", 6), a, "abcdefZ", 7);
    COPY("memcpy(a, \"z\", 0)", memcpy(a, "z", 0), a, "a", 1);
#elif defined(CASE_memmove)
    const char initial[] = "abcdef";
    for (unsigned i = 0; i < sizeof(initial); i++) a[i] = initial[i];
    COPY("a=\"abcdef\"; memmove(a+1, a, 6)", memmove(a + 1, a, 6), a + 1, "abcdef", 6);
    expect_bytes("右移后完整缓冲区", a, "aabcdef", 7);
    COPY("memmove(a, a+1, 6)", memmove(a, a + 1, 6), a, "abcdef", 6);
    COPY("memmove(a, a, 6)", memmove(a, a, 6), a, "abcdef", 6);
#elif defined(CASE_memcmp)
    EXPECT_TRUE("memcmp(\"a\\0x\", \"a\\0y\", 3) < 0", memcmp("a\0x", "a\0y", 3) < 0);
    EXPECT_EQ("memcmp(\"abc\", \"abc\", 3)", memcmp("abc", "abc", 3), 0);
    EXPECT_TRUE("memcmp(\"\\xff\", \"\\x7f\", 1) > 0", memcmp("\xff", "\x7f", 1) > 0);
    EXPECT_EQ("memcmp(\"x\", \"y\", 0)", memcmp("x", "y", 0), 0);
#elif defined(CASE_sprintf)
    EXPECT_EQ("sprintf(a, \"%s:%d:%u:%c:%%\", \"n\", -12, 34u, 'X')", sprintf(a, "%s:%d:%u:%c:%%", "n", -12, 34u, 'X'), 12);
    expect_bytes("sprintf → 字节（含终止符）", a, "n:-12:34:X:%\0", 13);
#elif defined(CASE_snprintf)
    EXPECT_EQ("snprintf(a, 5, \"%s\", \"abcdef\")", snprintf(a, 5, "%s", "abcdef"), 6);
    expect_bytes("snprintf → 截断及终止符", a, "abcd\0", 5);
    a[0] = 'Z';
    EXPECT_EQ("a[0]='Z'; snprintf(a, 0, \"%s\", \"abc\")", snprintf(a, 0, "%s", "abc"), 3);
    expect_bytes("长度 0 不改写目标", a, "Z", 1);
#elif defined(CASE_printf)
    EXPECT_EQ("printf(\"PUBLIC:%s:%d\\n\", \"n\", -12)", printf("PUBLIC:%s:%d\n", "n", -12), 13);
#endif
    const char ok[] = "ACCEPTANCE_OK\n";
    write(1, ok, sizeof(ok) - 1);
    _exit(0);
}
