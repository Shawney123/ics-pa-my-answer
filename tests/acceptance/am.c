/* Guest probes: no libc assertions or formatted output. Each needs only the
 * named AM feature plus its documented CPU/TRM prerequisites. */
#include <am.h>
#define ACCEPTANCE_GUEST
#include "report.h"
static void text(const char* s) {
    while (*s) putch(*s++);
}
#define check(condition) EXPECT_TRUE(#condition, condition)
static void passed(void) {
    text("ACCEPTANCE_OK\n");
    halt(0);
}
#if defined(CASE_yield) || defined(CASE_kcontext) || defined(CASE_switch)
static unsigned events;
#if defined(CASE_switch)
static unsigned active;
static unsigned turns[2];
#endif
#if defined(CASE_kcontext) || defined(CASE_switch)
static Context* contexts[2];
static unsigned char stacks[2][16384] __attribute__((aligned(16)));
static void thread(void* arg) {
    uintptr_t id = (uintptr_t)arg;
    check(id < 2);
#if defined(CASE_kcontext)
    check(id == 1);
    passed();
#else
    volatile uintptr_t cookie = 0x12340000 + id;
    for (unsigned i = 0; i < 4; i++) {
        check(active == id && cookie == 0x12340000 + id);
        turns[id]++;
        yield();
    }
    check(turns[0] == 4 && turns[1] == 4);
    passed();
#endif
}
#endif
static Context* handler(Event ev, Context* ctx) {
    if (ev.event != EVENT_YIELD)
        EXPECT_EQ("handler(ev, ctx): ev.event", ev.event, EVENT_YIELD);
    if (ctx == NULL) check(ctx != NULL);
    events++;
#if defined(CASE_yield)
    return ctx;
#elif defined(CASE_kcontext)
    return contexts[1];
#else
    if (events > 1) contexts[active] = ctx;
    active = (events == 1) ? 0 : 1 - active;
    return contexts[active];
#endif
}
#endif
int main(const char* args) {
#if defined(CASE_timer)
    check(ioe_init());
    AM_TIMER_UPTIME_T t;
    report_begin("ioe_read(AM_TIMER_UPTIME)，最多连续采样 100000 次", "时间不倒退且至少递增一次");
    ioe_read(AM_TIMER_UPTIME, &t);
    uint64_t first = t.us, prev = t.us;
    bool advanced = false;
    for (unsigned i = 0; i < 100000; i++) {
        ioe_read(AM_TIMER_UPTIME, &t);
        if (t.us < prev) {
            report_event("ACTUAL", "previous_us, current_us:");
            report_number("ACTUAL", prev);
            report_number("ACTUAL", t.us);
            report_event("FAIL", "");
            halt(1);
        }
        prev = t.us;
        if (t.us > first) {
            advanced = true;
            break;
        }
    }
    report_event("ACTUAL", "first_us, last_us:");
    report_number("ACTUAL", first);
    report_number("ACTUAL", prev);
    report_event(advanced ? "PASS" : "FAIL", "");
    if (!advanced) halt(1);
#elif defined(CASE_gpu_config)
    check(ioe_init());
    AM_GPU_CONFIG_T gpu;
    report_begin("ioe_read(AM_GPU_CONFIG)", "present=true, width>0, height>0");
    ioe_read(AM_GPU_CONFIG, &gpu);
    report_event("ACTUAL", "present, width, height:");
    report_number("ACTUAL", gpu.present);
    report_number("ACTUAL", gpu.width);
    report_number("ACTUAL", gpu.height);
    bool good = gpu.present && gpu.width > 0 && gpu.height > 0;
    report_event(good ? "PASS" : "FAIL", "");
    if (!good) halt(1);
#elif defined(CASE_yield)
    check(cte_init(handler));
    for (unsigned i = 0; i < 3; i++) {
        EXPECT_EQ("yield() → 累计 EVENT_YIELD 次数", (yield(), events), i + 1);
    }
#elif defined(CASE_kcontext) || defined(CASE_switch)
    check(cte_init(handler));
    for (uintptr_t i = 0; i < 2; i++) {
        Area stack = {stacks[i], stacks[i] + sizeof(stacks[i])};
        contexts[i] = kcontext(stack, thread, (void*)i);
        check(contexts[i] != NULL);
    }
    report_begin("yield() → 切换到新建上下文 thread(arg)", "进入 thread；保留入口参数和局部状态");
    yield();
    check(false);
#endif
    passed();
    return 0;
}
