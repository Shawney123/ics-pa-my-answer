/***************************************************************************************
* Copyright (c) 2014-2024 Zihao Yu, Nanjing University
*
* NEMU is licensed under Mulan PSL v2.
* You can use this software according to the terms and conditions of the Mulan PSL v2.
* You may obtain a copy of Mulan PSL v2 at:
*          http://license.coscl.org.cn/MulanPSL2
*
* THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
* EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT,
* MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
*
* See the Mulan PSL v2 for more details.
***************************************************************************************/

#include <isa.h>
#include <trace.h>
#ifdef CONFIG_HAS_TIMER
#include <signal.h>
extern volatile sig_atomic_t timer_pending;
#endif

word_t isa_raise_intr(word_t NO, vaddr_t epc) {
  cpu.mepc = epc;
  cpu.mcause = NO;
  cpu.mstatus = (cpu.mstatus & ~0x88u) | ((cpu.mstatus & 8) << 4) | 0x1800;
  IFDEF(CONFIG_TARGET_NATIVE_ELF, if (etrace) fprintf(stderr, "trap cause=%x epc=%x mtvec=%x\n", NO, epc, cpu.mtvec));
  return cpu.mtvec & ~3u;
}

word_t isa_query_intr() {
#ifdef CONFIG_HAS_TIMER
  if ((cpu.mstatus & 8) && timer_pending) {
    timer_pending = 0;
    return 0x80000007u;
  }
#endif
  return INTR_EMPTY;
}
