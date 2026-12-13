#ifndef NEMU_SDB_TOKEN_H
#define NEMU_SDB_TOKEN_H

#include <stdbool.h>

// 单字符运算符直接使用字符值，其余类型从 256 开始。
enum {
    TK_NOTYPE = 256,
    TK_EQ,
    TK_NE,
    TK_DEC,
    TK_HEX,
    TK_REG,
    TK_DEREF,
    TK_NEG,
    TK_AND,
};

typedef struct token {
    int type;
    char str[32];
} Token;

#define EXPR_MAX_TOKENS 32
extern Token tokens[EXPR_MAX_TOKENS];
extern int nr_token;
bool make_token(const char* e);
#endif
