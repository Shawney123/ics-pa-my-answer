/* Direct host harness. Compiled with -fno-builtin, student implementations linked. */
#include <klib.h>
#include <unistd.h>

void putch(char ch) { (void)write(1, &ch, 1); }
void halt(int code) { _exit(code); }
#define CHECK(c)                                      \
    do {                                              \
        if (!(c)) {                                   \
            const char msg[] = "FAIL klib: " #c "\n"; \
            (void)write(2, msg, sizeof(msg) - 1);     \
            _exit(1);                                 \
        }                                             \
    } while (0)

int main(void) {
    char a[32] = {0};
    CHECK(strlen("") == 0 && strlen("ics") == 3);
    CHECK(strcpy(a, "abc") == a && a[3] == 0);
    CHECK(strcmp(a, "abc") == 0 && strcmp("a", "b") < 0);
    CHECK(strncmp("abc", "abd", 2) == 0);
    CHECK(strcat(a, "de") == a && strcmp(a, "abcde") == 0);
    CHECK(memset(a, 'x', 5) == a && a[4] == 'x');
    CHECK(memcpy(a, "abcdef", 7) == a);
    CHECK(memmove(a + 1, a, 6) == a + 1 && memcmp(a, "aabcdef", 7) == 0);
    CHECK(memmove(a, a + 1, 6) == a && memcmp(a, "abcdef", 6) == 0);
    CHECK(strncpy(a, "x", 4) == a && a[0] == 'x' && a[1] == 0 && a[3] == 0);
    CHECK(sprintf(a, "%s:%d:%u", "n", -12, 34u) == 8 &&
          strcmp(a, "n:-12:34") == 0);
    const char ok[] =
        "PASS klib public tests (extend these with your own cases)\n";
    (void)write(1, ok, sizeof(ok) - 1);
    return 0;
}
