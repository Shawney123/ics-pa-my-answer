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
#include <memory/vaddr.h>
#include <memory/paddr.h>

paddr_t isa_mmu_translate(vaddr_t vaddr, int len, int type) {
  enum { V = 1, R = 2, W = 4, X = 8, A = 64, D = 128 };
  static const unsigned access[] = { [MEM_TYPE_IFETCH] = X, [MEM_TYPE_READ] = R, [MEM_TYPE_WRITE] = W };
  paddr_t table = cpu.satp << PAGE_SHIFT;
  for (int level = 1; level >= 0; level--) {
    unsigned vpn = (vaddr >> (PAGE_SHIFT + 10 * level)) & 1023;
    paddr_t slot = table + vpn * 4;
    word_t pte = paddr_read(slot, 4);
    if (!(pte & V) || ((pte & W) && !(pte & R))) return MEM_RET_FAIL;
    table = (pte >> 10) << PAGE_SHIFT;
    if (!(pte & (R | X))) continue;
    if (!(pte & access[type])) return MEM_RET_FAIL;
    if (level) {
      if (table & 0x3fffff) return MEM_RET_FAIL;
      table |= vaddr & 0x3ff000;
    }
    word_t flags = A | (type == MEM_TYPE_WRITE ? D : 0);
    if ((pte & flags) != flags) paddr_write(slot, 4, pte | flags);
    return table | MEM_RET_OK;
  }
  return MEM_RET_FAIL;
}
