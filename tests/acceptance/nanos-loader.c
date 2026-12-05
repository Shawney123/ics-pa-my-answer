/* Call the real static loader directly; no CPU, syscall or fs implementation
 * required. ELF segments target these owned host buffers, never arbitrary RAM. */
#include <common.h>
#include <elf.h>
#include <proc.h>
#include <unistd.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
static unsigned char fixture_file[1024];
static unsigned char fixture_segment[2][16];
static size_t fixture_offset;
void putch(char c) { write(1, &c, 1); }
void halt(int status) { _exit(status); }
int fs_open(const char* name, int flags, int mode) {
    assert(!strcmp(name, "/fixture-elf"));
    fixture_offset = 0;
    return 3;
}
size_t fs_read(int fd, void* buf, size_t len) {
    assert(fd == 3 && len <= sizeof(fixture_file) - fixture_offset);
    memcpy(buf, fixture_file + fixture_offset, len);
    fixture_offset += len;
    return len;
}
size_t fs_lseek(int fd, size_t offset, int whence) {
    assert(fd == 3);
    if (whence == SEEK_SET)
        fixture_offset = offset;
    else if (whence == SEEK_CUR)
        fixture_offset += offset;
    else if (whence == SEEK_END)
        fixture_offset = sizeof(fixture_file) + offset;
    else
        assert(0);
    assert(fixture_offset <= sizeof(fixture_file));
    return fixture_offset;
}
int fs_close(int fd) {
    assert(fd == 3);
    return 0;
}
#include "student-loader.c"
int main(void) {
    assert(sizeof(uintptr_t) == 8);
    memset(fixture_segment, 0x7b, sizeof(fixture_segment));
    Elf64_Ehdr header = {0};
    memcpy(header.e_ident, ELFMAG, SELFMAG);
    header.e_ident[EI_CLASS] = ELFCLASS64;
    header.e_ident[EI_DATA] = ELFDATA2LSB;
    header.e_ident[EI_VERSION] = EV_CURRENT;
    header.e_type = ET_EXEC;
    header.e_machine = EM_X86_64;
    header.e_version = EV_CURRENT;
    header.e_entry = (uintptr_t)&fixture_segment[0][1];
    header.e_ehsize = sizeof(header);
    header.e_phoff = sizeof(header);
    header.e_phentsize = sizeof(Elf64_Phdr);
    header.e_phnum = 2;
    memcpy(fixture_file, &header, sizeof(header));
    for (unsigned i = 0; i < 2; i++) {
        Elf64_Phdr ph = {.p_type = PT_LOAD,
                         .p_flags = PF_R | PF_W,
                         .p_offset = 512 + i * 16,
                         .p_vaddr = (uintptr_t)fixture_segment[i],
                         .p_filesz = 3,
                         .p_memsz = 8,
                         .p_align = 1};
        memcpy(fixture_file + header.e_phoff + i * sizeof(ph), &ph, sizeof(ph));
        memcpy(fixture_file + ph.p_offset, i ? "XYZ" : "abc", 3);
    }
    uintptr_t entry = loader(NULL, "/fixture-elf");
#if defined(CASE_segments)
    assert(!memcmp(fixture_segment[0], "abc", 3) &&
           !memcmp(fixture_segment[1], "XYZ", 3));
#elif defined(CASE_bss)
    for (unsigned i = 0; i < 2; i++) {
        for (unsigned j = 3; j < 8; j++) assert(fixture_segment[i][j] == 0);
        assert(fixture_segment[i][8] == 0x7b);
    }
#elif defined(CASE_entry)
    assert(entry == header.e_entry);
#endif
    puts("ACCEPTANCE_OK");
    return 0;
}
