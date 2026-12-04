/***************************************************************************************
* Copyright (c) 2014-2024 Zihao Yu, Nanjing University
*
* NEMU is licensed under Mulan PSL v2.
* You can use this software according to the terms and conditions of the Mulan PSL v2.
* You may obtain a copy of Mulan PSL v2 at:
*          http://license.coscl.org.cn/MulanPSL2
*
* THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
* EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT,
* MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
*
* See the Mulan PSL v2 for more details.
***************************************************************************************/

/* Infrastructure: parsing and routing, not the PA1 command implementations. */
#include "sdb.h"
#include <cpu/cpu.h>
#include <ctype.h>

static int cmd_help(char* args);
static int cmd_continue(char* args) {
    cpu_exec((uint64_t)-1);
    return 0;
}
static int cmd_quit(char* args) {
    nemu_state.state = NEMU_QUIT;
    return -1;
}

typedef struct {
    const char* name;
    const char* description;
    int (*handler)(char* args);
} Command;

static const Command commands[] = {
    {"help", "Display help [COMMAND]", cmd_help},
    {"c", "Continue execution", cmd_continue},
    {"q", "Exit NEMU", cmd_quit},
    {"si", "PA1.1: execute [N] instructions", cmd_si},
    {"info", "PA1.1/PA1.3: show r(egisters) or w(atchpoints)", cmd_info},
    {"x", "PA1.1: examine N words at EXPR", cmd_x},
    {"p", "PA1.2: evaluate EXPR", cmd_p},
    {"w", "PA1.3: watch EXPR", cmd_w},
    {"d", "PA1.3: delete watchpoint N", cmd_d},
};

static int cmd_help(char* args) {
    for (size_t i = 0; i < ARRLEN(commands); i++) {
        if (args == NULL || strcmp(args, commands[i].name) == 0) {
            printf("%s - %s\n", commands[i].name, commands[i].description);
            if (args != NULL) return 0;
        }
    }
    if (args != NULL) printf("Unknown command '%s'\n", args);
    return 0;
}

/* Mutates line, borrows args only for this call; no strtok global state. */
/*
  解析执行命令
  在 nemu/src/monitor/sdb/sdb.c:27 被调用
*/
int sdb_dispatch(char* line) {
    char* cmd = line;
    while (isspace((unsigned char)*cmd)) cmd++;
    if (!*cmd) return 0;
    char* args = cmd;
    while (*args && !isspace((unsigned char)*args)) args++;
    if (*args) *args++ = '\0';
    while (isspace((unsigned char)*args)) args++;
    char* end = args + strlen(args);
    while (end > args && isspace((unsigned char)end[-1])) *--end = '\0';
    if (!*args) args = NULL;

    for (size_t i = 0; i < ARRLEN(commands); i++) {
        if (strcmp(cmd, commands[i].name) == 0)
            return commands[i].handler(args);
    }
    printf("Unknown command '%s'\n", cmd);
    return 0;
}
