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

/* TODO[pa1.expr]: recursive evaluation, parentheses and precedence.
 * TODO[pa1.watchpoints]: registers, dereference and logical operations.
 * Lexer and token definitions live in lexer.c/token.h.
 */
#include "sdb.h"
#include "token.h"

word_t expr(char* e, bool* success) {
    /* Never report success until the entire expression has been validated. */
    *success = false;
    if (e == NULL || !make_token(e)) return 0;
    TODO();
    return 0;
}
