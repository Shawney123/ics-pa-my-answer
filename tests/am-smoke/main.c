#include <am.h>
/* Infrastructure only: deliberately no klib, IOE, CTE or student ISA tests. */
int main(const char* args) {
    const char* message = "AM_SMOKE_OK\n";
    while (*message) putch(*message++);
    return 0;
}
