/* Each binary calls only the selected student function and its dependencies.
 * Comparisons below use our own byte loop, never another unfinished klib API. */
#include <klib.h>
#include <unistd.h>
void putch(char ch) { (void)write(1, &ch, 1); }
void halt(int code) { _exit(code); }
#define CHECK(c)                                     \
    do {                                             \
        if (!(c)) {                                  \
            const char message[] = "FAIL: " #c "\n"; \
            write(2, message, sizeof(message) - 1);  \
            _exit(1);                                \
        }                                            \
    } while (0)
static int bytes(const void* a, const void* b, size_t n) {
    const unsigned char *x = a, *y = b;
    for (size_t i = 0; i < n; i++)
        if (x[i] != y[i]) return 0;
    return 1;
}
int main(void) {
    char a[64] = {0};
#if defined(CASE_strlen)
    CHECK(strlen("") == 0 && strlen("ics") == 3);
#elif defined(CASE_strcpy)
    CHECK(strcpy(a, "abc") == a && bytes(a, "abc\0", 4));
#elif defined(CASE_strncpy)
    a[4] = 'Z';
    CHECK(strncpy(a, "x", 4) == a && bytes(a, "x\0\0\0Z", 5));
    CHECK(strncpy(a, "abcd", 2) == a && a[0] == 'a' && a[1] == 'b' &&
          a[2] == 0);
#elif defined(CASE_strcat)
    a[0] = 'a';
    CHECK(strcat(a, "bc") == a && bytes(a, "abc\0", 4));
#elif defined(CASE_strcmp)
    CHECK(strcmp("abc", "abc") == 0 && strcmp("a", "b") < 0 &&
          strcmp("ab", "a") > 0);
    CHECK(strcmp("\xff", "\x7f") > 0);
#elif defined(CASE_strncmp)
    CHECK(strncmp("abc", "abd", 2) == 0 && strncmp("abc", "abd", 3) < 0 &&
          strncmp("x", "y", 0) == 0);
#elif defined(CASE_memset)
    a[5] = 'Z';
    CHECK(memset(a, 0x178, 5) == a && bytes(a, "xxxxxZ", 6));
    CHECK(memset(a, 0, 0) == a && a[0] == 'x');
#elif defined(CASE_memcpy)
    a[6] = 'Z';
    CHECK(memcpy(a, "abcdef", 6) == a && bytes(a, "abcdefZ", 7));
    CHECK(memcpy(a, "z", 0) == a && a[0] == 'a');
#elif defined(CASE_memmove)
    const char initial[] = "abcdef";
    for (unsigned i = 0; i < sizeof(initial); i++) a[i] = initial[i];
    CHECK(memmove(a + 1, a, 6) == a + 1 && bytes(a, "aabcdef", 7));
    CHECK(memmove(a, a + 1, 6) == a && bytes(a, "abcdef", 6));
    CHECK(memmove(a, a, 6) == a);
#elif defined(CASE_memcmp)
    CHECK(memcmp("a\0x", "a\0y", 3) < 0 && memcmp("abc", "abc", 3) == 0 &&
          memcmp("\xff", "\x7f", 1) > 0 && memcmp("x", "y", 0) == 0);
#elif defined(CASE_sprintf)
    CHECK(sprintf(a, "%s:%d:%u:%c:%%", "n", -12, 34u, 'X') == 12 &&
          bytes(a, "n:-12:34:X:%\0", 13));
#elif defined(CASE_snprintf)
    CHECK(snprintf(a, 5, "%s", "abcdef") == 6 && bytes(a, "abcd\0", 5));
    a[0] = 'Z';
    CHECK(snprintf(a, 0, "%s", "abc") == 3 && a[0] == 'Z');
#elif defined(CASE_printf)
    CHECK(printf("PUBLIC:%s:%d\n", "n", -12) == 13);
#endif
    const char ok[] = "ACCEPTANCE_OK\n";
    write(1, ok, sizeof(ok) - 1);
    _exit(0);
}
