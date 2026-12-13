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

#include "sdb.h"

#define NR_WP 32

typedef struct watchpoint {
  int NO;
  struct watchpoint *next;

  char *text;
  word_t value;

} WP;

static WP wp_pool[NR_WP] = {};
static WP *head = NULL, *free_ = NULL;

void init_wp_pool() {
  int i;
  for (i = 0; i < NR_WP; i ++) {
    wp_pool[i].NO = i;
    wp_pool[i].next = (i == NR_WP - 1 ? NULL : &wp_pool[i + 1]);
  }

  head = NULL;
  free_ = wp_pool;
}

void add_wp(char *text) {
  if (!free_) { puts("Watchpoint pool full"); return; }
  bool ok;
  word_t value = expr(text, &ok);
  if (!ok) return;
  WP *wp = free_;
  wp->text = strdup(text);
  if (!wp->text) { perror("strdup"); return; }
  wp->value = value;
  free_ = wp->next;
  wp->next = head;
  head = wp;
  printf("Watchpoint %d: %s\n", wp->NO, text);
}

void delete_wp(uint64_t id) {
  WP **link = &head;
  while (*link && (*link)->NO != id) link = &(*link)->next;
  WP *wp = *link;
  if (!wp) { puts("Unknown watchpoint"); return; }
  *link = wp->next;
  free(wp->text);
  wp->next = free_;
  free_ = wp;
}

void list_wp(void) {
  for (WP *wp = head; wp; wp = wp->next)
    printf("%d: %s = " FMT_WORD "\n", wp->NO, wp->text, wp->value);
}

bool check_wp(void) {
  bool stop = false;
  for (WP *wp = head; wp; wp = wp->next) {
    bool ok;
    word_t value = expr(wp->text, &ok);
    if (!ok) {
      printf("Watchpoint %d cannot evaluate %s\n", wp->NO, wp->text);
      stop = true;
    } else if (value != wp->value) {
      printf("Watchpoint %d: %s old=" FMT_WORD " new=" FMT_WORD "\n",
             wp->NO, wp->text, wp->value, value);
      wp->value = value;
      stop = true;
    }
  }
  return stop;
}

