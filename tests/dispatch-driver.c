/* Tests command routing only. Student command handlers are replaced by spies. */
#include <cpu/cpu.h>
#include "sdb.h"

NEMUState nemu_state = {.state = NEMU_STOP};
static int selected;
static uint64_t executed;
static char seen[128];
void cpu_exec(uint64_t n) { executed = n; }
static int spy(int command, char* args) {
    selected = command;
    snprintf(seen, sizeof(seen), "%s", args ? args : "<NULL>");
    return 0;
}
int cmd_si(char* args) { return spy(1, args); }
int cmd_info(char* args) { return spy(2, args); }
int cmd_x(char* args) { return spy(3, args); }
int cmd_p(char* args) { return spy(4, args); }
int cmd_w(char* args) { return spy(5, args); }
int cmd_d(char* args) { return spy(6, args); }
static int dispatch(const char* text) {
    char line[256];
    snprintf(line, sizeof(line), "%s", text);
    return sdb_dispatch(line);
}
int main(void) {
    assert(dispatch("") == 0);
    assert(dispatch(" \t\r\n") == 0);
    assert(dispatch("\t p\t 1 + ( 2 * 3 )  \r\n") == 0);
    assert(selected == 4 && strcmp(seen, "1 + ( 2 * 3 )") == 0);
    assert(dispatch("si") == 0 && selected == 1 && strcmp(seen, "<NULL>") == 0);
    assert(dispatch("w  $a0 == 4") == 0 && selected == 5 &&
           strcmp(seen, "$a0 == 4") == 0);
    assert(dispatch("d\t7") == 0 && selected == 6 && strcmp(seen, "7") == 0);
    assert(dispatch("info r") == 0 && selected == 2);
    assert(dispatch("x 2 0x80000000") == 0 && selected == 3);
    assert(dispatch("help q") == 0);
    assert(dispatch("help nonexistent") == 0);
    assert(dispatch("nonexistent") == 0);
    assert(dispatch("c") == 0 && executed == (uint64_t)-1);
    assert(dispatch("q") == -1 && nemu_state.state == NEMU_QUIT);
    puts("DISPATCH_OK");
    return 0;
}
