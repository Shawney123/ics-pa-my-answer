#include <proc.h>

#if defined(MULTIPROGRAM) && !defined(TIME_SHARING)
# define MULTIPROGRAM_YIELD() yield()
#else
# define MULTIPROGRAM_YIELD()
#endif

#define NAME(key) \
  [AM_KEY_##key] = #key,

static const char *keyname[256] __attribute__((used)) = {
  [AM_KEY_NONE] = "NONE",
  AM_KEYS(NAME)
};

size_t serial_write(const void *buf, size_t offset, size_t len) {
  MULTIPROGRAM_YIELD();
  for (size_t i = 0; i < len; i++) putch(((const char *)buf)[i]);
  return len;
}

static AM_INPUT_KEYBRD_T keys[64];
static unsigned head, tail;

unsigned poll_foreground(unsigned foreground) {
  for (;;) {
    AM_INPUT_KEYBRD_T key = io_read(AM_INPUT_KEYBRD);
    if (!key.keycode) return foreground;
    if (key.keycode >= AM_KEY_F1 && key.keycode <= AM_KEY_F3) {
      unsigned next = key.keycode - AM_KEY_F1 + 1;
      if (key.keydown && next != foreground) {
        head = tail = 0;
        return next;
      }
    } else if (tail - head < LENGTH(keys)) {
      keys[tail++ % LENGTH(keys)] = key;
    }
  }
}

size_t events_read(void *buf, size_t offset, size_t len) {
  MULTIPROGRAM_YIELD();
  AM_INPUT_KEYBRD_T key;
  if (current && current->screen) {
    if (head == tail) return 0;
    key = keys[head++ % LENGTH(keys)];
  } else key = io_read(AM_INPUT_KEYBRD);
  if (!key.keycode || !len) return 0;
  int n = snprintf(buf, len, "k%s %s\n", key.keydown ? "d" : "u", keyname[key.keycode]);
  return n < len ? n : len - 1;
}

size_t dispinfo_read(void *buf, size_t offset, size_t len) {
  AM_GPU_CONFIG_T cfg = io_read(AM_GPU_CONFIG);
  char info[64];
  int n = snprintf(info, sizeof(info), "WIDTH : %d\nHEIGHT : %d\n", cfg.width, cfg.height);
  if (offset >= n) return 0;
  if (len > n - offset) len = n - offset;
  memcpy(buf, info + offset, len);
  return len;
}

size_t fb_write(const void *buf, size_t offset, size_t len) {
  MULTIPROGRAM_YIELD();
  int width = io_read(AM_GPU_CONFIG).width;
  if ((offset | len) & 3) return -1;
  size_t pos = offset / 4, left = len / 4;
  const uint32_t *src = buf;
  if (current && current->screen) memcpy(current->screen + pos, buf, len);
  while (left) {
    size_t n = width - pos % width;
    if (n > left) n = left;
    io_write(AM_GPU_FBDRAW, pos % width, pos / width, (void *)src, n, 1, n == left);
    pos += n;
    src += n;
    left -= n;
  }
  return len;
}

void init_device() {
  Log("Initializing devices...");
  ioe_init();
}
