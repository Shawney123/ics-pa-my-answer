#include <nterm.h>
#include <stdarg.h>
#include <unistd.h>
#include <SDL.h>

char handle_key(SDL_Event *ev);

static void sh_printf(const char *format, ...) {
  static char buf[256] = {};
  va_list ap;
  va_start(ap, format);
  int len = vsnprintf(buf, 256, format, ap);
  va_end(ap);
  if (len > 0) term->write(buf, len < 256 ? len : 255);
}

static void sh_banner() {
  sh_printf("Built-in Shell in NTerm (NJU Terminal)\n\n");
}

static void sh_prompt() {
  sh_printf("sh> ");
}

static void sh_handle_cmd(const char *cmd) {
  char line[256], *args[32] = {};
  snprintf(line, sizeof(line), "%s", cmd);
  int n = 0;
  for (char *s = strtok(line, " \t\r\n"); s; s = strtok(NULL, " \t\r\n")) {
    if (n == 31) { sh_printf("too many arguments\n"); return; }
    args[n++] = s[0] == '$' ? getenv(s + 1) : s;
    if (!args[n - 1]) args[n - 1] = (char *)"";
  }
  if (!n) return;
  if (!strcmp(args[0], "echo")) {
    for (int i = 1; i < n; i++) sh_printf("%s%s", i > 1 ? " " : "", args[i]);
    sh_printf("\n");
  } else if (!strcmp(args[0], "export")) {
    char *eq = n == 2 ? strchr(args[1], '=') : NULL;
    if (!eq || eq == args[1]) { sh_printf("usage: export NAME=value\n"); return; }
    *eq = 0;
    setenv(args[1], eq + 1, 1);
  } else {
    execvp(args[0], args);
    sh_printf("cannot execute: %s\n", args[0]);
  }
}

void builtin_sh_run() {
  setenv("PATH", "/bin", 0);
  sh_banner();
  sh_prompt();

  while (1) {
    SDL_Event ev;
    if (SDL_PollEvent(&ev)) {
      if (ev.type == SDL_KEYUP || ev.type == SDL_KEYDOWN) {
        const char *res = term->keypress(handle_key(&ev));
        if (res) {
          sh_handle_cmd(res);
          sh_prompt();
        }
      }
    }
    refresh_terminal();
  }
}
