#include "token.h"
#include "sdb.h"

#include <debug.h>
#include <macro.h>
#include <regex.h>
#include <stdio.h>
#include <string.h>

static const struct {
    const char* regex;
    int type;
} rules[] = {
    {"^[[:space:]]+", TK_NOTYPE},
    {"^==", TK_EQ},
    {"^!=", TK_NE},
    {"^&&", TK_AND},
    {"^0[xX][[:xdigit:]]+", TK_HEX},
    {"^[0-9]+", TK_DEC},
    {"^\\$(\\$0|[[:alnum:]_]+)", TK_REG},
    {"^\\+", '+'},
    {"^-", '-'},
    {"^\\*", '*'},
    {"^/", '/'},
    {"^\\(", '('},
    {"^\\)", ')'},
};

static regex_t re[ARRLEN(rules)];
Token tokens[EXPR_MAX_TOKENS];
int nr_token;

void init_regex(void) {
    for (int i = 0; i < ARRLEN(rules); i++) {
        int ret = regcomp(&re[i], rules[i].regex, REG_EXTENDED);
        if (ret != 0) {
            char error[128];
            regerror(ret, &re[i], error, sizeof(error));
            panic("regex compilation failed: %s\n%s", error, rules[i].regex);
        }
    }
}

bool make_token(const char* e) {
    nr_token = 0;
    const char* cursor = e;
    while (*cursor) {
        regmatch_t match;
        int i = 0;
        while (i < ARRLEN(rules) &&
               regexec(&re[i], cursor, 1, &match, 0) != 0) {
            i++;
        }
        if (i == ARRLEN(rules)) {
            printf("Unexpected character at position %td: '%c'\n", cursor - e,
                   *cursor);
            return false;
        }

        const char* start = cursor;
        cursor += match.rm_eo;
        int type = rules[i].type;
        if (type == TK_NOTYPE) continue;
        if (type == TK_REG) start++;  // 寄存器名交给 ISA 检查，去掉前缀 '$'。

        size_t len = cursor - start;
        if (nr_token == EXPR_MAX_TOKENS) {
            printf("Expression exceeds %d tokens\n", EXPR_MAX_TOKENS);
            return false;
        }
        Token* token = &tokens[nr_token];
        if (len >= sizeof(token->str)) {
            printf("Token too long at position %td\n", start - e);
            return false;
        }
        token->type = type;
        memcpy(token->str, start, len);
        token->str[len] = '\0';
        nr_token++;
    }
    return true;
}
