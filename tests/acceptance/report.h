/* Tiny assertion reporter independent of student libc/printf. Flush each input
 * before entering student code, so aborts and timeouts retain the failing case. */
#ifndef ACCEPTANCE_REPORT_H
#define ACCEPTANCE_REPORT_H
#include <stdint.h>
#include <stddef.h>
#ifdef ACCEPTANCE_GUEST
#include <am.h>
static inline void report_char(char c) { putch(c); }
static inline void report_stop(void) { halt(1); }
#else
#include <unistd.h>
static inline void report_char(char c) { (void)write(2, &c, 1); }
static inline void report_stop(void) { _exit(1); }
#endif
static inline void report_text(const char *s) { while (*s) report_char(*s++); }
static inline void report_escaped(const char *s) {
    while (*s) {
        char c = *s++;
        if (c == '\n') report_text("\\n");
        else if (c == '\r') report_text("\\r");
        else if (c == '\t') report_text("\\t");
        else report_char(c);
    }
}
static inline void report_event(const char *key, const char *s) {
    report_text("\n@@PA:"); report_text(key); report_char('\t');
    report_escaped(s); report_char('\n');
}
static inline void report_number(const char *key, uint64_t n) {
    char digits[21]; unsigned i = 0;
    do { digits[i++] = '0' + n % 10; n /= 10; } while (n);
    report_text("\n@@PA:"); report_text(key); report_char('\t');
    while (i) report_char(digits[--i]);
    report_char('\n');
}
static inline void report_begin(const char *input, const char *expected) {
    report_event("INPUT", input); report_event("EXPECTED", expected);
}
static inline void report_equal(uint64_t actual, uint64_t expected) {
    report_number("EXPECTED", expected); report_number("ACTUAL", actual);
    report_event(actual == expected ? "PASS" : "FAIL", "");
    if (actual != expected) report_stop();
}
#define EXPECT_EQ(input, call, expected) do { \
    report_begin(input, #expected); \
    uint64_t report_want_ = (uint64_t)(expected); \
    report_number("EXPECTED", report_want_); \
    report_equal((uint64_t)(call), report_want_); \
} while (0)
#define EXPECT_TRUE(input, call) EXPECT_EQ(input, !!(call), 1)
static inline void report_bytes(const char *key, const void *data, size_t n) {
    const unsigned char *p = data; const char hex[] = "0123456789abcdef";
    report_text("\n@@PA:"); report_text(key); report_char('\t');
    for (size_t i = 0; i < n; i++) {
        if (i) report_char(' ');
        report_char(hex[p[i] >> 4]); report_char(hex[p[i] & 15]);
    }
    report_char('\n');
}
static inline void expect_bytes(const char *input, const void *a, const void *b, size_t n) {
    const unsigned char *x = a, *y = b; int ok = 1;
    report_event("INPUT", input); report_bytes("EXPECTED", b, n);
    report_bytes("ACTUAL", a, n);
    for (size_t i = 0; i < n; i++) if (x[i] != y[i]) ok = 0;
    report_event(ok ? "PASS" : "FAIL", "");
    if (!ok) report_stop();
}
#endif
