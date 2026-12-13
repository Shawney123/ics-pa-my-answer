#ifndef __PROC_H__
#define __PROC_H__

#include <common.h>
#include <memory.h>

#define STACK_SIZE (8 * PGSIZE)

typedef union {
  uint8_t stack[STACK_SIZE] PG_ALIGN;
  struct {
    Context *cp;
    AddrSpace as;
    // we do not free memory, so use `max_brk' to determine when to call _map()
    uintptr_t max_brk;
    unsigned id, ticks;
    uint32_t *screen;
  };
} PCB;

extern PCB *current;
extern bool batch;
unsigned poll_foreground(unsigned foreground);
Context *schedule(Context *prev);
Context *finish_process(Context *prev, int status);
Context *context_uload(PCB *p, const char *path, char **argv, char **envp);
uintptr_t loader(PCB *pcb, const char *filename);

#endif
