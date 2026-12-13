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
#include <memory/paddr.h>
#include <memory/vaddr.h>

static paddr_t translate(vaddr_t addr, int len, int type) {
  if (isa_mmu_check(addr, len, type) == MMU_DIRECT) return addr;
  paddr_t page = isa_mmu_translate(addr, len, type);
  Assert((page & PAGE_MASK) == MEM_RET_OK,
         "MMU: invalid access type=%d va=" FMT_WORD " pc=" FMT_WORD, type, addr, cpu.pc);
  return page | (addr & PAGE_MASK);
}

static word_t read_virtual(vaddr_t addr, int len, int type) {
  if (likely((addr & PAGE_MASK) + len <= PAGE_SIZE))
    return paddr_read(translate(addr, len, type), len);
  word_t data = 0;
  for (int i = 0; i < len; i++)
    data |= paddr_read(translate(addr + i, 1, type), 1) << (8 * i);
  return data;
}

word_t vaddr_ifetch(vaddr_t addr, int len) {
  return read_virtual(addr, len, MEM_TYPE_IFETCH);
}

word_t vaddr_read(vaddr_t addr, int len) {
  return read_virtual(addr, len, MEM_TYPE_READ);
}

void vaddr_write(vaddr_t addr, int len, word_t data) {
  if (likely((addr & PAGE_MASK) + len <= PAGE_SIZE)) {
    paddr_write(translate(addr, len, MEM_TYPE_WRITE), len, data);
    return;
  }
  paddr_t pa[sizeof(word_t)];
  for (int i = 0; i < len; i++) pa[i] = translate(addr + i, 1, MEM_TYPE_WRITE);
  for (int i = 0; i < len; i++) paddr_write(pa[i], 1, data >> (8 * i));
}
