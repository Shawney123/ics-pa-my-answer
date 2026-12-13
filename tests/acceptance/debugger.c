/* Link the student's command handler. CPU and memory are observable fixtures,
 * so checking si/x does not depend on completing the ISA or expression parser. */
#include <cpu/cpu.h>
#include <memory/paddr.h>
#include <memory/vaddr.h>
#include "sdb.h"
#include "report.h"

FILE* log_fp;
void assert_fail_msg(void) {}
static unsigned calls;
static uint64_t steps;
static unsigned displayed;
static unsigned listed;
static uint32_t memory[] = {0x1234abcd, 0x89abcdef, 0x31415926, 0x27182818};
void cpu_exec(uint64_t n) {
    calls++;
    steps = n;
}
void isa_reg_display(void) { displayed++; }
void list_wp(void) { listed++; }
uint8_t* guest_to_host(paddr_t addr) {
    assert(addr >= CONFIG_MBASE && addr - CONFIG_MBASE < sizeof(memory));
    return (uint8_t*)memory + (addr - CONFIG_MBASE);
}
paddr_t host_to_guest(uint8_t* p) {
    return CONFIG_MBASE + (p - (uint8_t*)memory);
}
word_t paddr_read(paddr_t addr, int len) {
    assert(len == 4);
    word_t value = 0;
    memcpy(&value, guest_to_host(addr), 4);
    return value;
}
word_t vaddr_read(vaddr_t addr, int len) { return paddr_read(addr, len); }
/* Only the literal address is supplied here. Full expressions have separate tests. */
word_t expr(char* text, bool* success) {
    char* end;
    unsigned long long value = strtoull(text, &end, 0);
    *success = end != text && *end == 0;
    return value;
}
static int invoke(int (*handler)(char*), const char* text) {
    char input[300];
    snprintf(input, sizeof(input), "%s%s%s", handler == cmd_si ? "si" : handler == cmd_x ? "x" : "info", text ? " " : "", text ? text : "");
    report_begin(input, "命令返回 0；调用次数和参数符合下列检查");
    char mutable[256];
    if (!text) return handler(NULL);
    snprintf(mutable, sizeof(mutable), "%s", text);
    return handler(mutable);
}
int main(void) {
#if defined(CASE_si)
    report_equal(invoke(cmd_si, NULL), 0);
    EXPECT_EQ("si → cpu_exec 调用次数", calls, 1);
    EXPECT_EQ("si → cpu_exec 步数", steps, 1);
    report_equal(invoke(cmd_si, "3"), 0);
    EXPECT_EQ("si 3 → 累计 cpu_exec 调用次数", calls, 2);
    EXPECT_EQ("si 3 → cpu_exec 步数", steps, 3);
#elif defined(CASE_si_args)
    const char* bad[] = {"-1", "abc", "1x", "1 2", "18446744073709551616"};
    for (unsigned i = 0; i < ARRLEN(bad); i++) {
        report_equal(invoke(cmd_si, bad[i]), 0);
        EXPECT_EQ("上一条非法 si 命令 → cpu_exec 调用次数", calls, 0);
    }
#elif defined(CASE_info_r)
    report_equal(invoke(cmd_info, "r"), 0);
    EXPECT_EQ("info r → isa_reg_display 调用次数", displayed, 1);
    report_equal(invoke(cmd_info, NULL), 0);
    EXPECT_EQ("info（缺参数）→ 调用次数保持 1", displayed, 1);
    report_equal(invoke(cmd_info, "invalid"), 0);
    EXPECT_EQ("info invalid → 调用次数保持 1", displayed, 1);
    EXPECT_EQ("非 info w 命令 → 不列出监视点", listed, 0);
    report_equal(invoke(cmd_info, "w"), 0);
    EXPECT_EQ("info w → list_wp 调用次数", listed, 1);
    EXPECT_EQ("info w → 不重复显示寄存器", displayed, 1);
#elif defined(CASE_x)
    char args[80];
    snprintf(args, sizeof(args), "2 0x%llx", (unsigned long long)CONFIG_MBASE);
    report_equal(invoke(cmd_x, args), 0);
#elif defined(CASE_x_args)
    const char* bad[] = {NULL, "1", "-1 0x0", "abc 0x0", "1 xyz", "1 0x0 extra"};
    for (unsigned i = 0; i < ARRLEN(bad); i++)
        report_equal(invoke(cmd_x, bad[i]), 0);
#endif
    puts("ACCEPTANCE_OK");
    return 0;
}
