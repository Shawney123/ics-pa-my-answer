#include <am.h>
#include <nemu.h>

#define SYNC_ADDR (VGACTL_ADDR + 4)

static int width, height;
void __am_gpu_init() {
    uint32_t size = inl(VGACTL_ADDR);
    width = size >> 16;
    height = size & 0xffff;
}

void __am_gpu_config(AM_GPU_CONFIG_T* cfg) {
    *cfg = (AM_GPU_CONFIG_T){.present = true,
                             .has_accel = false,
                             .width = width,
                             .height = height,
                             .vmemsz = width * height * 4};
}

void __am_gpu_fbdraw(AM_GPU_FBDRAW_T* ctl) {
    const uint32_t* pixels = ctl->pixels;
    volatile uint32_t* fb = (volatile uint32_t*)FB_ADDR;
    for (int j = 0; j < ctl->h; j++) {
        int y = ctl->y + j;
        if (y < 0 || y >= height) continue;
        for (int i = 0; i < ctl->w; i++) {
            int x = ctl->x + i;
            if (x >= 0 && x < width) fb[y * width + x] = pixels[j * ctl->w + i];
        }
    }
    if (ctl->sync) {
        outl(SYNC_ADDR, 1);
    }
}

void __am_gpu_status(AM_GPU_STATUS_T* status) { status->ready = true; }
