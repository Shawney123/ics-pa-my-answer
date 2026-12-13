/* TODO[pa1.expr]: recursive evaluation, parentheses and precedence.
 * TODO[pa1.watchpoints]: registers, dereference and logical operations.
 * Lexer and token definitions live in lexer.c/token.h.
 */
#include "sdb.h"
#include "token.h"
#include <isa.h>
#include <memory/paddr.h>
static bool check_parentheses(int p, int q);
bool is_value_token(int type);
bool is_op_token(int type);
bool fix();
int find_main_op(int p, int q);
word_t eval(int p, int q);

bool bad_expr = false;

word_t expr(char* e, bool* success) {
    /* Never report success until the entire expression has been validated. */
    *success = false;
    if (e == NULL || !make_token(e)) return 0;
    if (!fix()) {
        *success = false;
        return 0;
    }
    bad_expr = false;
    uint32_t result = eval(0, nr_token - 1);
    *success = !bad_expr;
    nr_token = 0;
    return result;
}

bool is_value_token(int type) {
    return (type == DEC) || (type == HEX) || (type == REG);
}

bool is_op_token(int type) {
    return (type == '+') || (type == '-') || (type == '*') || (type == '/') ||
           (type == '(') || (type == TK_EQ) || (type == TK_NE) || (type == AND);
}

static bool check_parentheses(int p, int q) {
    int len = q - p + 1;
    if (len < 2) {
        return false;
    }

    if (tokens[p].type != '(' || tokens[q].type != ')') {
        return false;
    }

    int stack = 0;

    for (int i = p; i <= q; i++) {
        if (tokens[i].type == '(') {
            stack++;
        } else if (tokens[i].type == ')') {
            stack--;
        }

        if (stack == 0 && i < q) {
            return false;
        }

        if (stack < 0) {
            return false;
        }
    }

    return stack == 0;
}

// 只要看*前一个 token 的类型, 我们就可以决定这个*是乘法还是指针解引用了
bool fix() {
    if (nr_token == 0) return false;
    if (tokens[nr_token - 1].type == '*') {
        printf("Invalid use of '*'\n");
        return false;
    }
    for (int i = 0; i < nr_token - 1; i++) {
        if (tokens[i].type != '*') {
            continue;
        }

        if (i == 0 || is_op_token(tokens[i - 1].type)) {
            tokens[i].type = REF;
        } else if (is_value_token(tokens[i - 1].type) ||
                   tokens[i - 1].type == ')') {
            tokens[i].type = MUL;
        } else {
            printf("Invalid use of '*'\n");
            return false;
        }
    }
    return true;
}

int find_main_op(int p, int q) {
    int parentheses = 0;
    int op_and = -1, op_eq = -1, op_add = -1, op_mul = -1;

    // note 相同符号，左边的优先级更高
    for (int i = p; i < q; i++) {
        if (tokens[i].type == '(') parentheses++;
        if (tokens[i].type == ')') parentheses--;
        if (parentheses != 0) {
            // note 说明现在在内层括号，此时一定不是 main_op
            continue;
        }

        switch (tokens[i].type) {
            case AND:
                op_and = i;
                break;
            case TK_EQ:
            case TK_NE:
                op_eq = i;
                break;
            case '+':
            case '-':
                op_add = i;
                break;
            case MUL:
            case '/':
                op_mul = i;
                break;
            default:
                break;
        }
    }

    // 按优先级从低到高选取（从右到左扫描，同一层取最右边，即最后赋值的）
    if (op_and != -1) return op_and;
    if (op_eq != -1) return op_eq;
    if (op_add != -1) return op_add;
    if (op_mul != -1) return op_mul;
    // note 检查解引用运算符，这种情况 * 只会出现在开头
    if (tokens[p].type == REF) return p;

    return -1;
    ;
}

word_t eval(int p, int q) {
    if (p > q) {
        printf("Bad expression\n");
        assert(0);
    } else if (p == q) {
        int type = tokens[p].type;
        switch (type) {
            case DEC:
                return (word_t)strtol(tokens[p].str, NULL, 10);
            case HEX:
                return (word_t)strtol(tokens[p].str, NULL, 16);
            case REG:
                bool success = false;
                word_t value = isa_reg_str2val(tokens[p].str, &success);

                if (!success) {
                    printf("Unknown register %s\n", tokens[p].str);
                    bad_expr = true;
                    return 0;
                }

                return value;
            default:
                printf("Bad expression\n");
                assert(0);
                break;
        }
    } else if (check_parentheses(p, q) == true) {
        return eval(p + 1, q - 1);
    } else {
        int op = find_main_op(p, q);
        if (op == -1) {
            printf("Bad expression\n");
            bad_expr = true;
            return 0;
        }
        word_t val1 = 0;
        word_t val2 = 0;

        if (tokens[op].type == REF) {
            val1 = eval(op + 1, q);
            return *(word_t*)guest_to_host(val1);
        } else {
            val1 = eval(p, op - 1);
            if(val1 == 0 && tokens[op].type == AND){
                return 0;
            }
            val2 = eval(op + 1, q);
        }
        switch (tokens[op].type) {
            case '+':
                return val1 + val2;
                break;
            case '-':
                return val1 - val2;
                break;
            case MUL:
                return val1 * val2;
                break;
            case '/':
                if (val2 == 0) {
                    printf("Division by zero\n");
                    bad_expr = true;
                    return 0;
                }
                return val1 / val2;
                break;
            case TK_EQ:
                return val1 == val2;
                break;
            case TK_NE:
                return val1 != val2;
                break;
            case AND:
                return val1 && val2;
                break;
            default:
                printf("Bad expression\n");
                bad_expr = true;
                return 0;
                break;
        }
    }
}
