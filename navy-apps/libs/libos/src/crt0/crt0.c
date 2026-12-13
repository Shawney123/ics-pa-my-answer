#include <stdint.h>
#include <stdlib.h>
#include <assert.h>

int main(int argc, char *argv[], char *envp[]);
extern char **environ;
extern void (*__init_array_start[])(void), (*__init_array_end[])(void);
void call_main(uintptr_t *args) {
  int argc = args[0];
  char **argv = (char **)(args + 1);
  environ = argv + argc + 1;
  for (void (**fn)(void) = __init_array_start; fn < __init_array_end; fn++) (*fn)();
  exit(main(argc, argv, environ));
  assert(0);
}
