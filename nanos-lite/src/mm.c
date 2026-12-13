#include <memory.h>
#include <proc.h>

static void *pf = NULL;

void* new_page(size_t nr_page) {
  assert(nr_page && nr_page <= ((uintptr_t)heap.end - (uintptr_t)pf) / PGSIZE);
  void *base = pf;
  pf = (char *)pf + nr_page * PGSIZE;
  return memset(base, 0, nr_page * PGSIZE);
}

#ifdef HAS_VME
static void* pg_alloc(int n) {
  return new_page(ROUNDUP(n, PGSIZE) / PGSIZE);
}
#endif

void free_page(void *p) {
  panic("not implement yet");
}

/* The brk() system call handler. */
int mm_brk(uintptr_t brk) {
#ifdef HAS_VME
  AddrSpace *as = &current->as;
  if (brk < (uintptr_t)as->area.start || brk > (uintptr_t)as->area.end - STACK_SIZE) return -1;
  if (brk > current->max_brk && ROUNDUP(brk, PGSIZE) - current->max_brk >
      (uintptr_t)heap.end - (uintptr_t)pf) return -1;
  while (current->max_brk < brk) {
    map(as, (void *)current->max_brk, new_page(1), MMAP_READ | MMAP_WRITE);
    current->max_brk += PGSIZE;
  }
#endif
  return 0;
}

void init_mm() {
  pf = (void *)ROUNDUP(heap.start, PGSIZE);
  Log("free physical pages starting from %p", pf);

#ifdef HAS_VME
  vme_init(pg_alloc, free_page);
#endif
}
