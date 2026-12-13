#include <am.h>
#include <nemu.h>
#include <klib.h>

static AddrSpace kas = {};
static void* (*pgalloc_usr)(int) = NULL;
static void (*pgfree_usr)(void*) = NULL;
static int vme_enable = 0;

static Area segments[] = {// Kernel memory mappings
                          NEMU_PADDR_SPACE};

#define USER_SPACE RANGE(0x40000000, 0x80000000)

static inline void set_satp(void* pdir) {
    uintptr_t mode = 1ul << (__riscv_xlen - 1);
    asm volatile("csrw satp, %0; sfence.vma" : : "r"(mode | ((uintptr_t)pdir >> 12)) : "memory");
}

static inline uintptr_t get_satp() {
    uintptr_t satp;
    asm volatile("csrr %0, satp" : "=r"(satp));
    return satp << 12;
}

bool vme_init(void* (*pgalloc_f)(int), void (*pgfree_f)(void*)) {
    pgalloc_usr = pgalloc_f;
    pgfree_usr = pgfree_f;

    kas.ptr = pgalloc_f(PGSIZE);

    int i;
    for (i = 0; i < LENGTH(segments); i++) {
        void* va = segments[i].start;
        for (; va < segments[i].end; va += PGSIZE) {
            map(&kas, va, va, MMAP_READ | MMAP_WRITE | MMAP_EXEC);
        }
    }

    set_satp(kas.ptr);
    vme_enable = 1;

    return true;
}

void protect(AddrSpace* as) {
    PTE* updir = (PTE*)(pgalloc_usr(PGSIZE));
    as->ptr = updir;
    as->area = USER_SPACE;
    as->pgsize = PGSIZE;
    // map kernel space
    memcpy(updir, kas.ptr, PGSIZE);
}

void unprotect(AddrSpace* as) {}

void __am_get_cur_as(Context* c) {
    c->pdir = (vme_enable ? (void*)get_satp() : NULL);
}

void __am_switch(Context* c) {
    if (vme_enable && c->pdir != NULL) {
        set_satp(c->pdir);
    }
}

void map(AddrSpace* as, void* va, void* pa, int prot) {
    uintptr_t addr = (uintptr_t)va;
    assert(!((addr | (uintptr_t)pa) & (PGSIZE - 1)));
    PTE *dir = as->ptr;
    PTE *pde = &dir[addr >> 22];
    if (!(*pde & 1)) *pde = ((uintptr_t)pgalloc_usr(PGSIZE) >> 2) | 1;
    PTE *pt = (PTE *)((*pde >> 10) << 12);
    PTE *pte = &pt[(addr >> 12) & 1023];
    assert(!(*pte & 1));
    uintptr_t flags = 1 | 0xc0; // valid, accessed, dirty
    if (prot & MMAP_READ) flags |= 2;
    if (prot & MMAP_WRITE) flags |= 6;
    if (prot & MMAP_EXEC) flags |= 8;
    if (as != &kas) flags |= 16;
    *pte = ((uintptr_t)pa >> 2) | flags;
}

Context* ucontext(AddrSpace* as, Area kstack, void* entry) {
    Context *c = kcontext(kstack, (void (*)(void *))entry, NULL);
    c->gpr[0] = (uintptr_t)kstack.end;
    c->pdir = as->ptr;
    return c;
}
