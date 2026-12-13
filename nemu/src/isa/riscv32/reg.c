#include "local-include/reg.h"
#include <isa.h>
#include <macro.h>
#include <nemu-types.h>
#include <stdio.h>
#include <string.h>

// 寄存器
const char* regs[] = {"$0", "ra", "sp",  "gp",  "tp", "t0", "t1", "t2",
                      "s0", "s1", "a0",  "a1",  "a2", "a3", "a4", "a5",
                      "a6", "a7", "s2",  "s3",  "s4", "s5", "s6", "s7",
                      "s8", "s9", "s10", "s11", "t3", "t4", "t5", "t6"};

void isa_reg_display(void) {
    for (int i = 0; i < ARRLEN(cpu.gpr); i++) {
        printf("%-4s " FMT_WORD "%s", reg_name(i), gpr(i),
               i % 4 == 3 ? "\n" : "  ");
    }
    printf("%-4s " FMT_WORD "\n", "pc", cpu.pc);
}

word_t isa_reg_str2val(const char* s, bool* success) {
    *success = false;
    if (s == NULL) {
        return 0;
    }

    if (strcmp(s, "0") == 0) s = "$0";
    for (int i = 0; i < ARRLEN(cpu.gpr); i++) {
        if (strcmp(s, reg_name(i)) == 0) {
            *success = true;
            return gpr(i);
        }
    }

    if (strcmp(s, "pc") == 0) {
        *success = true;
        return cpu.pc;
    }
    return 0;
}
