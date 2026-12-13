#pragma once
#include <common.h>

#ifdef CONFIG_TARGET_NATIVE_ELF
extern bool mtrace, dtrace, etrace;
void trace_elf(const char *path);
void trace_jump(vaddr_t pc, vaddr_t target, bool ret);
#endif
