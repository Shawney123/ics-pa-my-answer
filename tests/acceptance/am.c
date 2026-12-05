/* Guest probes: no libc assertions or formatted output. Each needs only the
 * named AM feature plus its documented CPU/TRM prerequisites. */
#include <am.h>
static void text(const char* s) {
    while (*s) putch(*s++);
}
static void check(bool ok) {
    if (!ok) {
        text("ACCEPTANCE_FAILED\n");
        halt(1);
    }
}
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
    check(ev.event == EVENT_YIELD && ctx != NULL);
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
    ioe_read(AM_TIMER_UPTIME, &t);
    uint64_t first = t.us, prev = t.us;
    bool advanced = false;
    for (unsigned i = 0; i < 100000; i++) {
        ioe_read(AM_TIMER_UPTIME, &t);
        check(t.us >= prev);
        prev = t.us;
        if (t.us > first) {
            advanced = true;
            break;
        }
    }
    check(advanced);
#elif defined(CASE_gpu_config)
    check(ioe_init());
    AM_GPU_CONFIG_T gpu;
    ioe_read(AM_GPU_CONFIG, &gpu);
    check(gpu.present && gpu.width > 0 && gpu.height > 0);
#elif defined(CASE_yield)
    check(cte_init(handler));
    for (unsigned i = 0; i < 3; i++) {
        yield();
        check(events == i + 1);
    }
#elif defined(CASE_kcontext) || defined(CASE_switch)
    check(cte_init(handler));
    for (uintptr_t i = 0; i < 2; i++) {
        Area stack = {stacks[i], stacks[i] + sizeof(stacks[i])};
        contexts[i] = kcontext(stack, thread, (void*)i);
        check(contexts[i] != NULL);
    }
    yield();
    check(false);
#endif
    passed();
    return 0;
}
