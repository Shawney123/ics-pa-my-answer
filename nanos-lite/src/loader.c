#include <proc.h>
#include <elf.h>
#include <fs.h>

#ifdef __LP64__
# define Elf_Ehdr Elf64_Ehdr
# define Elf_Phdr Elf64_Phdr
#else
# define Elf_Ehdr Elf32_Ehdr
# define Elf_Phdr Elf32_Phdr
#endif

uintptr_t loader(PCB *pcb, const char *filename) {
  int fd = fs_open(filename, 0, 0);
  if (fd < 0) return 0;
  Elf_Ehdr eh;
  if (fs_read(fd, &eh, sizeof(eh)) != sizeof(eh) ||
      memcmp(eh.e_ident, ELFMAG, SELFMAG) || eh.e_ident[EI_DATA] != ELFDATA2LSB ||
      eh.e_type != ET_EXEC || eh.e_phentsize != sizeof(Elf_Phdr) ||
#ifdef __riscv
      eh.e_machine != EM_RISCV || eh.e_ident[EI_CLASS] != ELFCLASS32
#else
      eh.e_machine != EM_X86_64 || eh.e_ident[EI_CLASS] != ELFCLASS64
#endif
  ) goto fail;
#ifdef HAS_VME
  uintptr_t high = (uintptr_t)pcb->as.area.start;
  bool executable = false;
#endif
  for (size_t i = 0; i < eh.e_phnum; i++) {
    Elf_Phdr ph;
    size_t pos = eh.e_phoff + i * sizeof(ph);
    if (pos < eh.e_phoff || fs_lseek(fd, pos, SEEK_SET) != pos ||
        fs_read(fd, &ph, sizeof(ph)) != sizeof(ph)) goto fail;
    if (ph.p_type != PT_LOAD) continue;
    if (ph.p_filesz > ph.p_memsz || ph.p_memsz > UINTPTR_MAX - ph.p_vaddr ||
        fs_lseek(fd, ph.p_offset, SEEK_SET) != ph.p_offset) goto fail;
#ifdef HAS_VME
    if (!ph.p_memsz) continue;
    uintptr_t va = ROUNDDOWN(ph.p_vaddr, PGSIZE);
    uintptr_t end = ph.p_vaddr + ph.p_memsz;
    if (va < high || end > (uintptr_t)pcb->as.area.end - STACK_SIZE) goto fail;
    int prot = (ph.p_flags & PF_R ? MMAP_READ : 0) | (ph.p_flags & PF_W ? MMAP_WRITE : 0)
             | (ph.p_flags & PF_X ? MMAP_EXEC : 0);
    if ((prot & MMAP_EXEC) && eh.e_entry >= ph.p_vaddr && eh.e_entry < end) executable = true;
    high = ROUNDUP(end, PGSIZE);
    size_t left = ph.p_filesz;
    for (; va < high; va += PGSIZE) {
      char *page = new_page(1);
      size_t skip = va < ph.p_vaddr ? ph.p_vaddr - va : 0;
      size_t n = left < PGSIZE - skip ? left : PGSIZE - skip;
      if (n && fs_read(fd, page + skip, n) != n) goto fail;
      left -= n;
      map(&pcb->as, (void *)va, page, prot);
    }
#else
    void *dst = (void *)ph.p_vaddr;
    if (fs_read(fd, dst, ph.p_filesz) != ph.p_filesz) goto fail;
    memset((char *)dst + ph.p_filesz, 0, ph.p_memsz - ph.p_filesz);
#endif
  }
#ifdef HAS_VME
  if (!executable) goto fail;
  pcb->max_brk = high;
#endif
  fs_close(fd);
  return eh.e_entry;
fail:
  fs_close(fd);
  return 0;
}

void naive_uload(PCB *pcb, const char *filename) {
  uintptr_t entry = loader(pcb, filename);
  assert(entry);
  Log("Jump to entry = %p", entry);
  ((void(*)())entry) ();
}

