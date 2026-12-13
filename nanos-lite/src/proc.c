#include <proc.h>
#include <fs.h>

#define MAX_NR_PROC 4

static PCB pcb[MAX_NR_PROC] __attribute__((used)) = {};
static PCB pcb_boot = {};
PCB *current = NULL;

void switch_boot_pcb() {
  current = &pcb_boot;
}

bool batch;
static unsigned users, completed;
static bool stress;

static void worker(void *arg) {
  Log("kernel thread %s started", (char *)arg);
  while (1) yield();
}

static void context_kload(PCB *p, void (*entry)(void *), void *arg) {
  p->cp = kcontext(RANGE(p->stack, p->stack + STACK_SIZE), entry, arg);
}

Context *context_uload(PCB *p, const char *path, char **argv, char **envp) {
  int fd = fs_open(path, 0, 0);
  if (fd < 0) return NULL;
  fs_close(fd);
  // Save the old image's strings before loading a replacement executable.
  char *base = new_page(STACK_SIZE / PGSIZE);
  uintptr_t top = (uintptr_t)base + STACK_SIZE;
  uintptr_t delta = 0;
#ifdef HAS_VME
  AddrSpace next;
  protect(&next);
  delta = (uintptr_t)next.area.end - top;
  for (uintptr_t page = (uintptr_t)base; page < top; page += PGSIZE)
    map(&next, (void *)(page + delta), (void *)page, MMAP_READ | MMAP_WRITE);
#endif
  uintptr_t sp = top, pointers[128];
  int count = 1;
  for (int i = 0; i < 2; i++) {
    char **v = i ? envp : argv;
    while (v && *v) {
      size_t n = strlen(*v) + 1;
      if (count >= LENGTH(pointers) - 2 || n > sp - (uintptr_t)base - sizeof(pointers) - 16) return NULL;
      sp -= n;
      memcpy((void *)sp, *v++, n);
      pointers[count++] = sp + delta;
    }
    if (!i) pointers[0] = count - 1;
    pointers[count++] = 0;
  }
  sp = ROUNDDOWN(sp - count * sizeof(uintptr_t), 16);
  memcpy((void *)sp, pointers, count * sizeof(uintptr_t));
#ifdef HAS_VME
  AddrSpace old = p->as;
  p->as = next;
#endif
  uintptr_t entry = loader(p, path);
  if (!entry) {
#ifdef HAS_VME
    p->as = old;
#endif
    return NULL;
  }
  p->cp = ucontext(&p->as, RANGE(p->stack, p->stack + STACK_SIZE), (void *)entry);
  p->cp->gpr[2] = p->cp->GPRx = sp + delta;
  fs_reset(p->id);
  return p->cp;
}

void init_proc(const char *args) {
  switch_boot_pcb();
  stress = args && !strcmp(args, "selftest");
  batch = stress || (args && *args == '/');
  char *argv[] = {stress ? "/bin/pa-test" : batch ? (char *)args : "/bin/nterm", NULL, NULL};
  char *envp[] = {"PATH=/bin", NULL};
  Log("Starting %s", argv[0]);
  context_kload(&pcb[0], worker, "background");
  users = stress || (args && !strcmp(args, "multi")) ? 2 : 1;
  for (unsigned i = 1; i <= users; i++) {
    pcb[i].id = i;
    if (stress) argv[1] = i == 1 ? "A" : "B";
    else if (i == 2) argv[0] = "/bin/hello";
    assert(context_uload(&pcb[i], argv[0], argv, envp));
  }
}

Context* schedule(Context *prev) {
  current->cp = prev;
  unsigned id = current == &pcb_boot ? users : current->id;
  do {
    id = (id + 1) % (users + 1);
  } while (!pcb[id].cp);
  current = &pcb[id];
  return current->cp;
}

Context *finish_process(Context *prev, int status) {
  if (!batch) {
    char *argv[] = {"/bin/nterm", NULL};
    Context *next = context_uload(current, argv[0], argv, NULL);
    assert(next);
    return next;
  }
  if (stress) {
    Log("process %d: timer preemptions=%d", current->id, current->ticks);
    assert(current->ticks && !status);
  }
  if (status || ++completed == users) halt(status);
  return schedule(NULL);
}
