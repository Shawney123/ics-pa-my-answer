#include "sdb.h"
#include "sdb-memory.h"
#include "token.h"

#include <errno.h>
#include <isa.h>
#include <nemu-types.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int precedence(int type) {
    switch (type) {
        case TK_AND:
            return 1;
        case TK_EQ:
        case TK_NE:
            return 2;
        case '+':
        case '-':
            return 3;
        case '*':
        case '/':
            return 4;
        default:
            return 0;
    }
}

// 先验证整个表达式，再短路求值。这样 0 && (1/0) 合法，0 && (1+) 仍然报错。
static bool validate(void) {
    int depth = 0;
    bool need_value = true;
    for (int i = 0; i < nr_token; i++) {
        int type = tokens[i].type;
        if (need_value) {
            if (type == '(')
                depth++;
            else if (type == '*')
                tokens[i].type = TK_DEREF;
            else if (type == '-')
                tokens[i].type = TK_NEG;
            else if (type == TK_DEC || type == TK_HEX || type == TK_REG)
                need_value = false;
            else
                return false;
        } else if (type == ')') {
            if (--depth < 0) return false;
        } else if (precedence(type)) {
            need_value = true;
        } else {
            return false;
        }
    }
    return !need_value && depth == 0;
}

// 同优先级取最右侧的二元运算符，使减法和除法保持左结合。
static int find_main_op(int p, int q) {
    int depth = 0, op = -1;
    for (int i = p; i <= q; i++) {
        int type = tokens[i].type;
        if (type == '(') depth++;
        if (type == ')') depth--;
        if (depth != 0) continue;
        int priority = precedence(type);
        if (priority && (op < 0 || priority <= precedence(tokens[op].type)))
            op = i;
    }
    return op;
}

static bool eval(int p, int q, word_t* result) {
    const Token* first = &tokens[p];
    if (p == q) {
        if (first->type == TK_REG) {
            bool ok = false;
            *result = isa_reg_str2val(first->str, &ok);
            if (!ok) printf("Unknown register: $%s\n", first->str);
            return ok;
        }
        errno = 0;
        unsigned long long value =
            strtoull(first->str, NULL, first->type == TK_HEX ? 16 : 10);
        if (errno == ERANGE || value > (word_t)-1) {
            printf("Number out of range: %s\n", first->str);
            return false;
        }
        *result = (word_t)value;
        return true;
    }

    int op = find_main_op(p, q);
    if (op < 0) {
        // 没有顶层二元运算符，只可能是外层括号或前缀运算符。
        if (first->type == '(') return eval(p + 1, q - 1, result);
        word_t value;
        if (!eval(p + 1, q, &value)) return false;
        if (first->type == TK_NEG) {
            *result = -value;
        } else {
            const uint8_t* data = sdb_words(value, 1);
            if (!data) {
                printf("Cannot dereference " FMT_WORD " outside RAM\n", value);
                return false;
            }
            uint32_t word;
            memcpy(&word, data, sizeof(word));
            *result = word;
        }
        return true;
    }

    word_t left, right;
    if (!eval(p, op - 1, &left)) return false;
    if (tokens[op].type == TK_AND && !left) {
        *result = 0;
        return true;
    }
    if (!eval(op + 1, q, &right)) return false;
    switch (tokens[op].type) {
        case '+':
            *result = left + right;
            break;
        case '-':
            *result = left - right;
            break;
        case '*':
            *result = left * right;
            break;
        case '/':
            if (!right) {
                puts("Division by zero");
                return false;
            }
            *result = left / right;
            break;
        case TK_EQ:
            *result = left == right;
            break;
        case TK_NE:
            *result = left != right;
            break;
        case TK_AND:
            *result = left && right;
            break;
        default:
            return false;
    }
    return true;
}

word_t expr(char* e, bool* success) {
    *success = false;
    if (!e || !make_token(e)) return 0;
    if (!validate()) {
        puts("Invalid expression");
        return 0;
    }
    word_t result;
    *success = eval(0, nr_token - 1, &result);
    return *success ? result : 0;
}
