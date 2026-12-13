/* Host interaction only. Command routing lives in command.c. */
#include "sdb.h"
#include <cpu/cpu.h>
#include <readline/history.h>
#include <readline/readline.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <utils.h>

static bool is_batch_mode = false;

void sdb_set_batch_mode(void) { is_batch_mode = true; }

void sdb_mainloop(void) {
    if (is_batch_mode) {
        cpu_exec((uint64_t)-1);
        return;
    }
    char* line;
    while ((line = readline("(nemu) ")) != NULL) {
        if (*line) {
            add_history(line);
        } else if (history_length > 0) {
            // 分发器会原地切分命令，不能直接修改历史记录。
            HIST_ENTRY* last = history_get(history_base + history_length - 1);
            free(line);
            line = last ? strdup(last->line) : NULL;
            if (!line) continue;
        }
#ifdef CONFIG_DEVICE
        extern void sdl_clear_event_queue(void);
        sdl_clear_event_queue();
#endif
        int result = sdb_dispatch(line);
        free(line);
        if (result < 0) break;
    }
    /* EOF is a normal user exit too (including redirected stdin). */
    if (nemu_state.state == NEMU_STOP) nemu_state.state = NEMU_QUIT;
}

void init_sdb(void) {
    init_regex();
    init_wp_pool();
}
