#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/time.h>
#include <assert.h>

static int evtdev = -1;
static int fbdev = -1;
static int screen_w = 0, screen_h = 0;
static int canvas_w, canvas_h;

uint32_t NDL_GetTicks() {
  struct timeval t;
  gettimeofday(&t, NULL);
  return (uint32_t)t.tv_sec * 1000 + t.tv_usec / 1000;
}

int NDL_PollEvent(char *buf, int len) {
  if (len < 2) return 0;
  int n = read(evtdev, buf, len - 1);
  if (n <= 0) return 0;
  buf[n] = 0;
  return 1;
}

void NDL_OpenCanvas(int *w, int *h) {
  if (getenv("NWM_APP")) {
    int fbctl = 4;
    fbdev = 5;
    screen_w = *w; screen_h = *h;
    char buf[64];
    int len = sprintf(buf, "%d %d", screen_w, screen_h);
    // let NWM resize the window and create the frame buffer
    write(fbctl, buf, len);
    while (1) {
      // 3 = evtdev
      int nread = read(3, buf, sizeof(buf) - 1);
      if (nread <= 0) continue;
      buf[nread] = '\0';
      if (strcmp(buf, "mmap ok") == 0) break;
    }
    close(fbctl);
  } else {
    char info[64] = {};
    int fd = open("/proc/dispinfo", O_RDONLY);
    assert(fd >= 0);
    int n = read(fd, info, sizeof(info) - 1);
    close(fd);
    assert(n > 0);
    int fields = sscanf(info, "WIDTH : %d HEIGHT : %d", &screen_w, &screen_h);
    assert(fields == 2);
    if (fbdev < 0) fbdev = open("/dev/fb", O_WRONLY);
    assert(fbdev >= 0);
  }
  if (!*w) *w = screen_w;
  if (!*h) *h = screen_h;
  assert(*w > 0 && *h > 0 && *w <= screen_w && *h <= screen_h);
  canvas_w = *w;
  canvas_h = *h;
}

void NDL_DrawRect(uint32_t *pixels, int x, int y, int w, int h) {
  int stride = w;
  if (x < 0) { pixels -= x; w += x; x = 0; }
  if (y < 0) { pixels -= y * stride; h += y; y = 0; }
  if (w > canvas_w - x) w = canvas_w - x;
  if (h > canvas_h - y) h = canvas_h - y;
  if (w <= 0 || h <= 0) return;
  x += (screen_w - canvas_w) / 2;
  y += (screen_h - canvas_h) / 2;
  for (int i = 0; i < h; i++) {
    lseek(fbdev, ((y + i) * screen_w + x) * 4, SEEK_SET);
    write(fbdev, pixels + i * stride, w * 4);
  }
}

void NDL_OpenAudio(int freq, int channels, int samples) {
}

void NDL_CloseAudio() {
}

int NDL_PlayAudio(void *buf, int len) {
  return 0;
}

int NDL_QueryAudio() {
  return 0;
}

int NDL_Init(uint32_t flags) {
  if (getenv("NWM_APP")) {
    evtdev = 3;
  } else if (evtdev < 0) {
    evtdev = open("/dev/events", O_RDONLY);
  }
  return evtdev < 0 ? -1 : 0;
}

void NDL_Quit() {
  if (evtdev >= 0) close(evtdev);
  if (fbdev >= 0) close(fbdev);
  evtdev = fbdev = -1;
}
