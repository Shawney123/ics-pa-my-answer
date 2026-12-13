#include <SDL.h>
#include <fixedptc.h>
#include <assert.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>

static volatile int owner;

static void test_sdl(void) {
  assert(SDL_Init(0) == 0);
  SDL_Surface *s = SDL_SetVideoMode(16, 16, 32, SDL_HWSURFACE);
  SDL_FillRect(s, NULL, 0x112233);
  SDL_Rect dst = {-1, -1, 0, 0};
  SDL_BlitSurface(s, NULL, s, &dst);
  assert(dst.w == 15 && dst.h == 15 && *(uint32_t *)s->pixels == 0x112233);
  SDL_UpdateRect(s, 0, 0, 0, 0);
  SDL_FreeSurface(s);
  SDL_Event key = {.key = {SDL_KEYDOWN, {SDLK_A}}};
  assert(SDL_PushEvent(&key) == 0 && SDL_PollEvent(&key));
  assert(SDL_GetKeyState(NULL)[SDLK_A]);
  SDL_Quit();
  fixedpt x = fixedpt_rconst(-1.5);
  assert(fixedpt_floor(x) == -2 * FIXEDPT_ONE && fixedpt_ceil(x) == -FIXEDPT_ONE);
  assert(fixedpt_div(fixedpt_mul(x, FIXEDPT_TWO), FIXEDPT_TWO) == x);
}

int main(int argc, char **argv, char **envp) {
  assert(argc == 2 && !argv[2] && !strcmp(getenv("PATH"), "/bin"));
  int id = argv[1][0];
  if (id == 'X') {
    assert(!strcmp(getenv("TEST"), "exec"));
    puts("EXEC PASS");
    return 0;
  }
  assert(id == 'A' || id == 'B');
  assert(!owner);
  owner = id;
  int fd = open("/share/files/num", O_RDONLY);
  assert(fd == 3 && lseek(fd, 0, SEEK_END) == 5000);
  char buf[6] = {};
  assert(read(fd, buf, 5) == 0 && lseek(fd, 0, SEEK_SET) == 0);
  assert(read(fd, buf, 5) == 5 && !strcmp(buf, "1001\n"));
  char *p = malloc(16384);
  assert(p);
  uintptr_t edge = ((uintptr_t)p + 8191) & ~4095u;
  uint32_t marker = 0x12340000u | id, value;
  asm volatile("sw %0, -2(%1)" : : "r"(marker), "r"(edge) : "memory");
  printf("RUN %c owner=%p heap=%p\n", id, &owner, p);
  fflush(stdout);
  // No system calls or cooperative yields inside this interval.
  for (volatile unsigned i = 0; i < 1000000; i++) assert(owner == id);
  asm volatile("lw %0, -2(%1)" : "=r"(value) : "r"(edge) : "memory");
  assert(value == marker && read(fd, buf, 5) == 5 && !strcmp(buf, "1002\n"));
  close(fd);
  free(p);
  test_sdl();
  uint32_t start = SDL_GetTicks();
  SDL_Delay(3);
  assert(SDL_GetTicks() - start >= 3);
  printf("PASS %c\n", id);
  fflush(stdout);
  if (id == 'A') {
    char *next[] = {argv[0], "X", NULL};
    char *env[] = {"PATH=/bin", "TEST=exec", NULL};
    assert(execve("/bin/no-such-program", next, env) == -1 && errno == ENOENT);
    execve(argv[0], next, env);
    assert(0);
  }
  return 0;
}
