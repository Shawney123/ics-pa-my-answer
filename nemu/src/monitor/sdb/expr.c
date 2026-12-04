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
