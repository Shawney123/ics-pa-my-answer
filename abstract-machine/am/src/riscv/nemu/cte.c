#include <am.h>
#include <riscv/riscv.h>
#include <klib.h>

static Context* (*user_handler)(Event, Context*) = NULL;
void __am_get_cur_as(Context *c);
void __am_switch(Context *c);

Context* __am_irq_handle(Context* c) {
    if (user_handler) {
        __am_get_cur_as(c);
        Event ev = {0};
        switch (c->mcause) {
            case 0x80000007u:
                ev.event = EVENT_IRQ_TIMER;
                break;
            case 11:
                c->mepc += 4;
                ev.event = c->GPR1 == (uintptr_t)-1 ? EVENT_YIELD : EVENT_SYSCALL;
                break;
            default:
                ev.event = EVENT_ERROR;
                break;
        }

        c = user_handler(ev, c);
        assert(c != NULL);
        __am_switch(c);
    }

    return c;
}

extern void __am_asm_trap(void);

bool cte_init(Context* (*handler)(Event, Context*)) {
    // initialize exception entry
    asm volatile("csrw mtvec, %0" : : "r"(__am_asm_trap));
    asm volatile("csrw mscratch, zero");

    // register event handler
    user_handler = handler;

    return true;
}

Context* kcontext(Area kstack, void (*entry)(void*), void* arg) {
    Context* c = (Context*)kstack.end - 1;
    memset(c, 0, sizeof(*c));
    c->mepc = (uintptr_t)entry;
    c->mstatus = 0x1880;
    c->gpr[2] = (uintptr_t)kstack.end;
    c->gpr[10] = (uintptr_t)arg;
    return c;
}

void yield() {
#ifdef __riscv_e
    asm volatile("li a5, -1; ecall");
#else
    asm volatile("li a7, -1; ecall");
#endif
}

bool ienabled() {
    uintptr_t status;
    asm volatile("csrr %0, mstatus" : "=r"(status));
    return (status & 8) != 0;
}

void iset(bool enable) {
    if (enable) asm volatile("csrsi mstatus, 8" ::: "memory");
    else asm volatile("csrci mstatus, 8" ::: "memory");
}
