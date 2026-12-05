#ifndef __ISA_RISCV_H__
#define __ISA_RISCV_H__

#include <common.h>

/*
  寄存器结构体
  note 在 nemu/include/isa.h:24 里通过宏来变成CPU_state
*/
typedef struct {
    word_t gpr[MUXDEF(CONFIG_RVE, 16, 32)];
    vaddr_t pc;
} MUXDEF(CONFIG_RV64, riscv64_CPU_state, riscv32_CPU_state);

// decode
typedef struct {
    uint32_t inst;
} MUXDEF(CONFIG_RV64, riscv64_ISADecodeInfo, riscv32_ISADecodeInfo);

#define isa_mmu_check(vaddr, len, type) (MMU_DIRECT)

#endif
