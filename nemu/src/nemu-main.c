#include <common.h>

void init_monitor(int, char*[]);
void am_init_monitor();
void engine_start();
int is_exit_status_bad();

int main(int argc, char* argv[]) {
    /* Initialize the monitor. */
#ifdef CONFIG_TARGET_AM
    am_init_monitor();
#else
    init_monitor(argc, argv);
#endif

    /* Start engine. */
    // note monitor的初始化结束后，代码会进入简易调试器(Simple
    // Debugger)的主循环sdb_mainloop()
    engine_start();

    return is_exit_status_bad();
}
