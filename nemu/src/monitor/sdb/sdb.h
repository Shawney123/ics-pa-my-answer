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

#ifndef __SDB_H__
#define __SDB_H__

#include <common.h>

/* Stable facade used by monitor and CPU. */
void init_regex(void);
void init_wp_pool(void);
void add_wp(char *text);
void delete_wp(uint64_t id);
void list_wp(void);
bool check_wp(void);
int sdb_dispatch(char *line);
int cmd_si(char *args);
int cmd_info(char *args);
int cmd_x(char *args);
int cmd_p(char *args);
int cmd_w(char *args);
int cmd_d(char *args);
word_t expr(char *e, bool *success);

#endif
