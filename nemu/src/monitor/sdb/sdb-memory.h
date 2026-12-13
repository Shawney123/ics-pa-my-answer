#ifndef NEMU_SDB_MEMORY_H
#define NEMU_SDB_MEMORY_H

#include <memory/paddr.h>
#include <nemu-types.h>
#include <stddef.h>
#include <stdint.h>

// 先检查剩余空间，再做地址转换，避免地址截断或 count * 4 溢出。
static inline const uint8_t* sdb_words(uint64_t addr, uint64_t count) {
    if (addr > PMEM_RIGHT || !in_pmem((paddr_t)addr) ||
        count > (PMEM_RIGHT - addr + 1) / sizeof(uint32_t)) {
        return NULL;
    }
    return guest_to_host((paddr_t)addr);
}

#endif
