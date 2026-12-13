/* Student workspace. Do not move command parsing into the readline loop.
 * Each handler receives the complete argument string, or NULL.
 * Contract: return 0 to continue, -1 only to exit the monitor.
 * TODO[pa1.debugger]: si/info r/x; validate missing and invalid arguments.
 * TODO[pa1.expr]: p; preserve internal whitespace in the expression.
 * TODO[pa1.watchpoints]: w/d/info w; hook checking into cpu-exec.c.
 */
#include "sdb.h"
#include <cpu/cpu.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include "isa.h"
#include "memory/paddr.h"

static int pending(const char* stage, const char* command) {
    printf("LAB_TODO[%s]: implement '%s' in src/monitor/sdb/commands.c\n",
           stage, command);
    return 0;
}

int cmd_si(char* args) {
    if (args == NULL || *args == '\0') {
        cpu_exec(1);
        return 0;
    }

    if (strpbrk(args, ",; \t\n") != NULL || *args == '-') {
        printf("Unknown args '%s'\n", args);
        return 0;
    }

    char* end;
    errno = 0;

    unsigned long long num = strtoull(args, &end, 10);

    if (end == args || *end != '\0') {
        printf("Unknown args '%s'\n", args);
        return 0;
    }

    if (args[0] == '-') {
        printf("args should be unsigned integer\n");
        return 0;
    }

    if (errno == ERANGE) {
        printf("args out of range\n");
        return 0;
    }

    cpu_exec((uint64_t)num);
    return 0;
}

// 寄存器在 nemu/src/isa/riscv32/reg.c
int cmd_info(char* args) {
    if (args == NULL || *args == '\0') {
        printf("Please input 'r' or 'w'\n");
        return 0;
    }

    if (strcmp(args, "r") == 0) {
        isa_reg_display();
    } else if (strcmp(args, "w") == 0) {
        // todo
    } else {
        printf("Unknown args '%s'\n", args);
    }
    return 0;
}

// todo 目前还没有表达式求值，假定是EXPR只能是一个十六进制数
int cmd_x(char* args) {
    if (args == NULL || *args == '\0') {
        printf("The command is like to x N EXPR\n");
        return 0;
    }

    if (args[0] == '-') {
        printf("Unknown args '%s'\n", args);
    }

    char* token_n = strtok(args, " ");
    char* token_expr = strtok(NULL, " ");
    char* token_unexpt = strtok(NULL, " ");

    if (token_expr == NULL || token_unexpt != NULL) {
        printf("The command is like to x N EXPR\n");
        return 0;
    }

    if (token_n[0] == '-') {
        printf("args should be unsigned integer\n");
        return 0;
    }

    char* end;
    errno = 0;

    uint64_t num_n = strtoull(token_n, &end, 10);

    if (token_n == end || *end != '\0') {
        printf("Unknown args '%s'\n", args);
        return 0;
    }

    if(errno == ERANGE){
        printf("args out of range\n");
        return 0;
    }

    if (token_expr[0] == '-') {
        printf("args should be unsigned integer\n");
        return 0;
    }

    uint64_t num_expr = strtoull(token_expr, &end, 16);

    if (end == token_expr || *end != '\0') {
        printf("Invalid hexadecimal EXPR '%s'\n", token_expr);
        return 0;
    }
    if (errno == ERANGE) {
        printf("EXPR out of range\n");
        return 0;
    }

    if(num_n == 0){
        return 0;
    }

    if(num_n > UINT64_MAX >> 2){
        printf("addr out of memory\n");
        return 0;
    }

    uint64_t total_bytes = num_n << 2;

    if(!in_pmem(num_expr) || !in_pmem(num_expr + total_bytes -1)){
        printf("addr out of memory\n");
        return 0;
    }

    uint32_t* addr = (uint32_t* )guest_to_host(num_expr);
    if (addr == NULL) {
        printf("addr out of memory\n");
        return 0;
    }

    for (uint64_t i = 0; i < num_n; i++) {
        uint32_t word = 0;
        memcpy(&word, (const uint8_t*)addr + i * 4, sizeof(word));
        printf("0x%08x%s", word, (i % 4 == 3 || i == num_n - 1) ? "\n" : "  ");
    }

    return 0;
}

int cmd_p(char *args) {
  bool success = false;
  word_t val = expr(args, &success);

  if (!success) {
    printf("Invalid expression: %s\n", args ? args : "");
    return 0;
  }

  printf("0x%08x (%u)\n", val, val);
  return 0;
}
int cmd_w(char* args) { return pending("pa1.watchpoints", "w"); }
int cmd_d(char* args) { return pending("pa1.watchpoints", "d"); }
