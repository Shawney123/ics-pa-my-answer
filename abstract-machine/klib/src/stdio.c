#include <am.h>
#include <klib.h>
#include <klib-macros.h>
#include <stdarg.h>

#if !defined(__ISA_NATIVE__) || defined(__NATIVE_USE_KLIB__)

typedef struct { char* buf; size_t cap, used; bool console; } Output;

static void emit(Output* out, char ch) {
    if (out->console) putch(ch);
    else if (out->used + 1 < out->cap) out->buf[out->used] = ch;
    out->used++;
}

// Two 32-bit halves avoid dependencies on a 64-bit divide runtime on RV32.
static unsigned digit(uint64_t* n, unsigned base) {
    uint64_t q = 0;
    unsigned r = 0;
    for (int i = 63; i >= 0; i--) {
        r = r * 2 + ((*n >> i) & 1);
        if (r >= base) { r -= base; q |= UINT64_C(1) << i; }
    }
    *n = q;
    return r;
}

static int format(Output out, const char* fmt, va_list ap) {
    while (*fmt) {
        if (*fmt != '%') { emit(&out, *fmt++); continue; }
        fmt++;
        bool left = false, zero = false, prefix = false;
        while (*fmt == '-' || *fmt == '0' || *fmt == '#') {
            left |= *fmt == '-'; zero |= *fmt == '0'; prefix |= *fmt == '#'; fmt++;
        }
        int width = 0, len = 0;
        while (*fmt >= '0' && *fmt <= '9') width = width * 10 + (*fmt++ - '0');
        while (*fmt == 'l') { fmt++; len++; }
        if (*fmt == 'z') { fmt++; len = 1; }
        if (!*fmt) break;
        char spec = *fmt++, buf[24], *end = buf + sizeof(buf), *p = end;
        const char* sign = "";
        int n;
        if (spec == 's') {
            p = va_arg(ap, char*);
            if (!p) p = "(null)";
            n = strlen(p);
        } else if (spec == 'c' || spec == '%') {
            *--p = spec == '%' ? '%' : va_arg(ap, int);
            n = 1;
        } else {
            uint64_t value;
            unsigned base = spec == 'o' ? 8 : spec == 'x' || spec == 'X' || spec == 'p' ? 16 : 10;
            if (spec == 'd' || spec == 'i') {
                int64_t v = len == 2 ? va_arg(ap, long long) : len ? va_arg(ap, long) : va_arg(ap, int);
                value = v;
                if (v < 0) { sign = "-"; value = -value; }
            } else if (spec == 'p') {
                value = (uintptr_t)va_arg(ap, void*);
                sign = "0x";
            } else if (spec == 'u' || base != 10) {
                value = len == 2 ? va_arg(ap, unsigned long long) : len ? va_arg(ap, unsigned long) : va_arg(ap, unsigned);
                if (prefix && value && base == 16) sign = spec == 'X' ? "0X" : "0x";
            } else { emit(&out, '%'); emit(&out, spec); continue; }
            const char* digits = spec == 'X' ? "0123456789ABCDEF" : "0123456789abcdef";
            do { *--p = digits[digit(&value, base)]; } while (value);
            n = end - p;
        }
        int pad = width - n - (int)strlen(sign);
        if (!left && !zero) while (pad > 0) { emit(&out, ' '); pad--; }
        while (*sign) emit(&out, *sign++);
        if (!left) while (pad > 0) { emit(&out, '0'); pad--; }
        while (n--) emit(&out, *p++);
        while (pad-- > 0) emit(&out, ' ');
    }
    if (out.cap) out.buf[out.used < out.cap ? out.used : out.cap - 1] = 0;
    return out.used;
}

int printf(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int n = format((Output){.console = true}, fmt, ap);
    va_end(ap);
    return n;
}

int vsprintf(char* out, const char* fmt, va_list ap) {
    return vsnprintf(out, SIZE_MAX, fmt, ap);
}

int sprintf(char* out, const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int n = vsprintf(out, fmt, ap);
    va_end(ap);
    return n;
}

int snprintf(char* out, size_t n, const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int written = vsnprintf(out, n, fmt, ap);
    va_end(ap);
    return written;
}

int vsnprintf(char* out, size_t n, const char* fmt, va_list ap) {
    return format((Output){.buf = out, .cap = n}, fmt, ap);
}

#endif
