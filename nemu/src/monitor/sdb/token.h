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
