#include <common.h>
#include "syscall.h"
#include <fs.h>
#include <proc.h>
#include <sys/time.h>
int mm_brk(uintptr_t brk);
Context *do_syscall(Context *c) {
  uintptr_t a[] = {c->GPR1, c->GPR2, c->GPR3, c->GPR4};
#ifdef STRACE
  Log("syscall %d(%x, %x, %x) file=%s", a[0], a[1], a[2], a[3],
      a[0] == SYS_open ? (char *)a[1] : fs_name(a[1]));
#endif

  switch (a[0]) {
    case SYS_gettimeofday: {
      struct timeval *tv = (void *)a[1];
      uint64_t us = io_read(AM_TIMER_UPTIME).us;
      // RV32 has no native 64-bit division and AM links without libgcc.
      uint32_t rem = 0, sec = 0;
      for (int i = 63; i >= 0; i--) {
        rem = rem * 2 + ((us >> i) & 1);
        sec = sec * 2 + (rem >= 1000000);
        if (rem >= 1000000) rem -= 1000000;
      }
      tv->tv_sec = sec;
      tv->tv_usec = rem;
      c->GPRx = 0;
      break;
    }
    case SYS_exit: {
      if (batch) halt(a[1]);
      char *argv[] = {"/bin/nterm", NULL};
      Context *next = context_uload(current, argv[0], argv, NULL);
      assert(next);
      return next;
    }
    case SYS_execve: {
      Context *next = context_uload(current, (char *)a[1], (char **)a[2], (char **)a[3]);
      if (next) return next;
      c->GPRx = -2; // ENOENT
      break;
    }
    case SYS_yield: yield(); c->GPRx = 0; break;
    case SYS_brk: c->GPRx = mm_brk(a[1]); break;
    case SYS_open: c->GPRx = fs_open((char *)a[1], a[2], a[3]); break;
    case SYS_close: c->GPRx = fs_close(a[1]); break;
    case SYS_read: c->GPRx = fs_read(a[1], (void *)a[2], a[3]); break;
    case SYS_write: c->GPRx = fs_write(a[1], (void *)a[2], a[3]); break;
    case SYS_lseek: c->GPRx = fs_lseek(a[1], a[2], a[3]); break;
    default: panic("Unhandled syscall ID = %d", a[0]);
  }
  return c;
}
