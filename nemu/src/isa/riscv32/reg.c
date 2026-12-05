#include "local-include/reg.h"
#include <isa.h>

// 寄存器
const char* regs[] = {"$0", "ra", "sp",  "gp",  "tp", "t0", "t1", "t2",
                      "s0", "s1", "a0",  "a1",  "a2", "a3", "a4", "a5",
                      "a6", "a7", "s2",  "s3",  "s4", "s5", "s6", "s7",
                      "s8", "s9", "s10", "s11", "t3", "t4", "t5", "t6"};

void isa_reg_display() {
  int nr_reg = sizeof(regs) / sizeof(regs[0]);
  // 每行打印 4 个寄存器，共 8 行，终端更紧凑
  for (int i = 0; i < nr_reg; i++) {
    printf("%-4s 0x%08x %-10u%s",
           regs[i],
           gpr(i),
           gpr(i),
           (i % 4 == 3) ? "\n" : "  ");
  }
  printf("%-4s 0x%08x %-10u\n", "pc", cpu.pc, cpu.pc);
}

word_t isa_reg_str2val(const char* s, bool* success) {
    *success = false;
    if (s == NULL) {
        return 0;
    }

    int nr_reg = sizeof(regs) / sizeof(regs[0]);
    for (int i = 0; i < nr_reg; i++) {
        if (strcmp(s, regs[i]) == 0) {
            *success = true;
            // return cpu.gpr[i];
            return gpr(i);
        }
    }

    if (strcmp(s, "pc") == 0) {
        *success = true;
        return cpu.pc;
    }
    return 0;
}
