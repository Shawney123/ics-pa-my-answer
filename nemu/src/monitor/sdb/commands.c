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

/* Student workspace. Do not move command parsing into the readline loop.
 * Each handler receives the complete argument string, or NULL.
 * Contract: return 0 to continue, -1 only to exit the monitor.
 * TODO[pa1.debugger]: si/info r/x; validate missing and invalid arguments.
 * TODO[pa1.expr]: p; preserve internal whitespace in the expression.
 * TODO[pa1.watchpoints]: w/d/info w; hook checking into cpu-exec.c.
 */
#include "sdb.h"

static int pending(const char* stage, const char* command) {
    printf("LAB_TODO[%s]: implement '%s' in src/monitor/sdb/commands.c\n",
           stage, command);
    return 0;
}

int cmd_si(char* args) { return pending("pa1.debugger", "si"); }
int cmd_info(char* args) { return pending("pa1.debugger", "info"); }
int cmd_x(char* args) { return pending("pa1.debugger", "x"); }
int cmd_p(char* args) { return pending("pa1.expr", "p"); }
int cmd_w(char* args) { return pending("pa1.watchpoints", "w"); }
int cmd_d(char* args) { return pending("pa1.watchpoints", "d"); }
