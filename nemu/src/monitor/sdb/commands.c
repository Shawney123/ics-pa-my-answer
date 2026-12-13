#include "sdb.h"
#include "sdb-memory.h"

#include <cpu/cpu.h>
#include <ctype.h>
#include <errno.h>
#include <inttypes.h>
#include <isa.h>
#include <nemu-types.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// 分发器已去掉首尾空白；返回计数之后的参数，不改写表达式。
static char* parse_count(char* args, uint64_t* count) {
    if (!args || !isdigit((unsigned char)*args)) return NULL;
    char* end;
    errno = 0;
    unsigned long long n = strtoull(args, &end, 10);
    if (errno == ERANGE || n > UINT64_MAX ||
        (*end && !isspace((unsigned char)*end))) {
        return NULL;
    }
    while (isspace((unsigned char)*end)) end++;
    *count = n;
    return end;
}

int cmd_si(char* args) {
    uint64_t count = 1;
    if (args) {
        char* rest = parse_count(args, &count);
        if (!rest || *rest) {
            puts("Usage: si [N]");
            return 0;
        }
    }
    cpu_exec(count);
    return 0;
}

// TODO[pa1.watchpoints]: w/d/info w; hook checking into cpu-exec.c.
static int pending(const char* command) {
    printf(
        "LAB_TODO[pa1.watchpoints]: implement '%s' in "
        "src/monitor/sdb/commands.c\n",
        command);
    return 0;
}

int cmd_info(char* args) {
    if (args && strcmp(args, "r") == 0) {
        isa_reg_display();
    } else if (args && strcmp(args, "w") == 0) {
        return pending("info w");
    } else {
        puts("Usage: info r|w");
    }
    return 0;
}

int cmd_x(char* args) {
    uint64_t count;
    char* text = parse_count(args, &count);
    if (!text || !*text) {
        puts("Usage: x N EXPR");
        return 0;
    }
    bool ok;
    word_t addr = expr(text, &ok);
    if (!ok || count == 0) return 0;

    const uint8_t* data = sdb_words(addr, count);
    if (!data) {
        printf("Memory range outside RAM at " FMT_WORD "\n", addr);
        return 0;
    }
    for (uint64_t i = 0; i < count; i++) {
        uint32_t word;
        memcpy(&word, data + i * sizeof(word), sizeof(word));
        printf("0x%08" PRIx32 "%s", word,
               (i % 4 == 3 || i + 1 == count) ? "\n" : "  ");
    }
    return 0;
}

int cmd_p(char* args) {
    if (!args) {
        puts("Usage: p EXPR");
        return 0;
    }
    bool ok;
    word_t value = expr(args, &ok);
    if (ok) printf(FMT_WORD "\n", value);
    return 0;
}

int cmd_w(char* args) { return pending("w"); }
int cmd_d(char* args) { return pending("d"); }
