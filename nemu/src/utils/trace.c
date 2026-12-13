#include <trace.h>
#ifdef CONFIG_TARGET_NATIVE_ELF
#include <elf.h>

bool mtrace, dtrace, etrace;
typedef struct {
  uint32_t start, size;
  char *name;
} Function;
static Function *functions;
static size_t count;

static void read_at(FILE *file, long offset, void *out, size_t size) {
  Assert(fseek(file, offset, SEEK_SET) == 0 && fread(out, 1, size, file) == size,
         "Truncated ELF at %ld", offset);
}

void trace_elf(const char *path) {
  FILE *file = fopen(path, "rb");
  Assert(file, "Cannot open %s", path);
  Elf32_Ehdr eh;
  read_at(file, 0, &eh, sizeof(eh));
  Assert(!memcmp(eh.e_ident, ELFMAG, SELFMAG) && eh.e_ident[EI_CLASS] == ELFCLASS32 &&
         eh.e_machine == EM_RISCV && eh.e_shentsize == sizeof(Elf32_Shdr), "Not RV32 ELF: %s", path);
  Elf32_Shdr *sh = calloc(eh.e_shnum, sizeof(*sh));
  assert(sh);
  read_at(file, eh.e_shoff, sh, eh.e_shnum * sizeof(*sh));
  for (int i = 0; i < eh.e_shnum; i++) {
    if (sh[i].sh_type != SHT_SYMTAB) continue;
    assert(sh[i].sh_link < eh.e_shnum);
    Elf32_Shdr strtab = sh[sh[i].sh_link];
    char *strings = calloc((size_t)strtab.sh_size + 1, 1);
    assert(strings);
    read_at(file, strtab.sh_offset, strings, strtab.sh_size);
    size_t n = sh[i].sh_size / sizeof(Elf32_Sym);
    functions = realloc(functions, (n + count) * sizeof(*functions));
    assert(functions);
    for (size_t j = 0; j < n; j++) {
      Elf32_Sym sym;
      read_at(file, sh[i].sh_offset + j * sizeof(sym), &sym, sizeof(sym));
      if (ELF32_ST_TYPE(sym.st_info) != STT_FUNC || sym.st_shndx == SHN_UNDEF) continue;
      assert(sym.st_name < strtab.sh_size);
      functions[count++] = (Function){sym.st_value, sym.st_size, strdup(strings + sym.st_name)};
    }
    free(strings);
  }
  free(sh);
  fclose(file);
}

void trace_jump(vaddr_t pc, vaddr_t target, bool ret) {
  static int depth;
  if (!count) return;
  vaddr_t at = ret ? pc : target;
  const char *name = "?";
  for (size_t i = 0; i < count; i++) {
    Function *f = &functions[i];
    if (at == f->start || at - f->start < f->size) { name = f->name; break; }
  }
  if (ret && depth) depth--;
  fprintf(stderr, FMT_WORD ": %*s%s [%s@" FMT_WORD "]\n", pc,
          depth < 64 ? depth * 2 : 128, "", ret ? "ret" : "call", name, target);
  if (!ret) depth++;
}
#endif
