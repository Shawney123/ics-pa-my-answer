#include <am.h>
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>

#define KEYDOWN_MASK 0x8000

#define KEY_QUEUE_LEN 1024
static int key_queue[KEY_QUEUE_LEN] = {};
static int key_f = 0, key_r = 0;
static SDL_mutex* key_queue_lock = NULL;
static SDL_threadID video_thread;
static bool quit_requested;

#define XX(k) [SDL_SCANCODE_##k] = AM_KEY_##k,
static int keymap[256] = {AM_KEYS(XX)};

static void sdl_fail(const char* operation) {
    fprintf(stderr, "native input: %s failed: %s\n", operation, SDL_GetError());
    abort();
}

static int event_thread(void* args) {
    SDL_Event event;
    while (1) {
        // PeepEvents only consumes the queue. PumpEvents/WaitEvent would call the
        // window backend from this worker, which is not the SDL video thread.
        int count = SDL_PeepEvents(&event, 1, SDL_GETEVENT, SDL_FIRSTEVENT,
                                   SDL_LASTEVENT);
        if (count <= 0) {
            SDL_Delay(1);
            continue;
        }
        switch (event.type) {
            case SDL_QUIT:
                // SDL teardown must not race ongoing rendering on the video thread.
                __atomic_store_n(&quit_requested, true, __ATOMIC_RELEASE);
                return 0;
            case SDL_KEYDOWN:
            case SDL_KEYUP: {
                SDL_Keysym k = event.key.keysym;
                int keydown = event.key.type == SDL_KEYDOWN;
                int scancode = k.scancode;
                if (scancode >= 0 &&
                    scancode < (int)(sizeof(keymap) / sizeof(keymap[0])) &&
                    keymap[scancode] != 0) {
                    int am_code =
                        keymap[scancode] | (keydown ? KEYDOWN_MASK : 0);
                    SDL_LockMutex(key_queue_lock);
                    int next = (key_r + 1) % KEY_QUEUE_LEN;
                    if (next != key_f) {
                        key_queue[key_r] = am_code;
                        key_r = next;
                    }
                    SDL_UnlockMutex(key_queue_lock);
                    void __am_send_kbd_intr();
                    __am_send_kbd_intr();
                }
                break;
            }
        }
    }
}

void __am_input_poll() {
    if (video_thread == 0 || SDL_ThreadID() != video_thread) return;
    SDL_PumpEvents();
    if (__atomic_load_n(&quit_requested, __ATOMIC_ACQUIRE)) halt(0);
}

void __am_input_init() {
    video_thread = SDL_ThreadID();
    key_queue_lock = SDL_CreateMutex();
    if (key_queue_lock == NULL) sdl_fail("SDL_CreateMutex");
    if (SDL_CreateThread(event_thread, "event thread", NULL) == NULL)
        sdl_fail("SDL_CreateThread");
}

void __am_input_config(AM_INPUT_CONFIG_T* cfg) { cfg->present = true; }

void __am_input_keybrd(AM_INPUT_KEYBRD_T* kbd) {
    int k = AM_KEY_NONE;

    SDL_LockMutex(key_queue_lock);
    if (key_f != key_r) {
        k = key_queue[key_f];
        key_f = (key_f + 1) % KEY_QUEUE_LEN;
    }
    SDL_UnlockMutex(key_queue_lock);

    kbd->keydown = (k & KEYDOWN_MASK ? true : false);
    kbd->keycode = k & ~KEYDOWN_MASK;
}
