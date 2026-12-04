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

#ifndef NEMU_SDB_TOKEN_H
#define NEMU_SDB_TOKEN_H
#include <common.h>

enum {
    TK_NOTYPE = 256,
    TK_EQ,

    /* TODO: Add more token types */

};

typedef struct token {
    int type;
    char str[32];
} Token;

/* TODO[pa1.expr]: bound both token count and token length before writing. */
#define EXPR_MAX_TOKENS 32
extern Token tokens[EXPR_MAX_TOKENS];
extern int nr_token;
bool make_token(char* e);
#endif
