#include <common.h>
#include "syscall.h"
#include <fs.h>
int mm_brk(uintptr_t brk);
void do_syscall(Context *c) {
  uintptr_t a[] = {c->GPR1, c->GPR2, c->GPR3, c->GPR4};
#ifdef STRACE
  Log("syscall %d(%x, %x, %x) file=%s", a[0], a[1], a[2], a[3],
      a[0] == SYS_open ? (char *)a[1] : fs_name(a[1]));
#endif

  switch (a[0]) {
    case SYS_exit: halt(a[1]); break;
    case SYS_yield: yield(); c->GPRx = 0; break;
    case SYS_brk: c->GPRx = mm_brk(a[1]); break;
    case SYS_open: c->GPRx = fs_open((char *)a[1], a[2], a[3]); break;
    case SYS_close: c->GPRx = fs_close(a[1]); break;
    case SYS_read: c->GPRx = fs_read(a[1], (void *)a[2], a[3]); break;
    case SYS_write: c->GPRx = fs_write(a[1], (void *)a[2], a[3]); break;
    case SYS_lseek: c->GPRx = fs_lseek(a[1], a[2], a[3]); break;
    default: panic("Unhandled syscall ID = %d", a[0]);
  }
}
