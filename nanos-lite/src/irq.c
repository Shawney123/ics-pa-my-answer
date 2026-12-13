#include <proc.h>
Context *do_syscall(Context *c);

static Context* do_event(Event e, Context* c) {
  switch (e.event) {
    case EVENT_IRQ_TIMER:
      current->ticks++;
#ifdef TIME_SHARING
      return schedule(c);
#else
      break;
#endif
    case EVENT_YIELD: return schedule(c);
    case EVENT_SYSCALL: return do_syscall(c);
    default: panic("Unhandled event ID = %d", e.event);
  }

  return c;
}

void init_irq(void) {
  Log("Initializing interrupt/exception handler...");
  cte_init(do_event);
}
