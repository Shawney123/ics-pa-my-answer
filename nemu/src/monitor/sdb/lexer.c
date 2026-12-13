#include "token.h"

/* We use the POSIX regex functions to process regular expressions.
 * Type 'man regex' for more information about POSIX regex functions.
 */
#include <regex.h>

static struct rule {
    const char* regex;
    int token_type;
} rules[] = {

    /* TODO: Add more rules.
     * Pay attention to the precedence level of different rules.
     */

    {" +", TK_NOTYPE},  // spaces
    {"==", TK_EQ},      // equal
    {"!=", TK_NE},      // not equal
    {"&&", AND},        // and

     {"0[xX](0|[1-9a-fA-F][0-9a-fA-F]{0,29})",HEX},     // hex
    {"0|[1-9][0-9]{0,31}", DEC},                                     // dec
    {"\\$((\\$0)|(ra|sp|gp|tp|pc|s[0-9]|s1[01]|t[0-6]|a[0-7]))", REG},  // reg

    {"\\+", '+'},  // plus
    {"-", '-'},    // sub
    {"\\*", '*'},  // mul or reference
    {"/", '/'},    // div

    {"\\(", '('},  // lbra
    {"\\)", ')'},  // rbra

};

#define NR_REGEX ARRLEN(rules)

static regex_t re[NR_REGEX] = {};

/* Rules are used for many times.
 * Therefore we compile them only once before any usage.
 在初始化建议调试器时也跟着初始化了 见 nemu/src/monitor/sdb/sdb.c
 */
void init_regex() {
    int i;
    char error_msg[128];
    int ret;

    for (i = 0; i < NR_REGEX; i++) {
        ret = regcomp(&re[i], rules[i].regex, REG_EXTENDED);
        if (ret != 0) {
            regerror(ret, &re[i], error_msg, 128);
            panic("regex compilation failed: %s\n%s", error_msg,
                  rules[i].regex);
        }
    }
}

Token tokens[EXPR_MAX_TOKENS] = {};
int nr_token = 0;

bool make_token(char* e) {
    int position = 0;
    int i;
    regmatch_t pmatch;

    nr_token = 0;

    while (e[position] != '\0') {
        /* Try all rules one by one. */
        for (i = 0; i < NR_REGEX; i++) {
            if (regexec(&re[i], e + position, 1, &pmatch, 0) == 0 &&
                pmatch.rm_so == 0) {  // 开始偏移为0，也是就匹配必须从这个子串的第一个字符开始
                char* substr_start = e + position;
                int substr_len = pmatch.rm_eo;

                Log("match rules[%d] = \"%s\" at position %d with len %d: %.*s",
                    i, rules[i].regex, position, substr_len, substr_len,
                    substr_start);

                position += substr_len;

                // 当前 re[i] 匹配成功了，于是跳到rules[i]去处理子串
                switch (rules[i].token_type) {
                    case TK_NOTYPE:
                        break;
                    case TK_EQ:
                        strncpy(tokens[nr_token].str, substr_start, substr_len);
                        tokens[nr_token].str[substr_len] = '\0';
                        tokens[nr_token].type = TK_EQ;
                        nr_token++;
                        break;
                    case TK_NE:
                        strncpy(tokens[nr_token].str, substr_start, substr_len);
                        tokens[nr_token].str[substr_len] = '\0';
                        tokens[nr_token].type = TK_NE;
                        nr_token++;
                        break;
                    case AND:
                        strncpy(tokens[nr_token].str, substr_start, substr_len);
                        tokens[nr_token].str[substr_len] = '\0';
                        tokens[nr_token].type = AND;
                        nr_token++;
                        break;
                    case DEC:
                        strncpy(tokens[nr_token].str, substr_start, substr_len);
                        tokens[nr_token].str[substr_len] = '\0';
                        tokens[nr_token++].type = DEC;
                        break;
                    case HEX:
                        strncpy(tokens[nr_token].str, substr_start, substr_len);
                        tokens[nr_token].str[substr_len] = '\0';
                        tokens[nr_token].type = HEX;
                        nr_token++;
                        break;
                    case REG:
                        // 跳过 `$`
                        strncpy(tokens[nr_token].str, substr_start + 1,
                                substr_len - 1);
                        tokens[nr_token].str[substr_len - 1] = '\0';
                        tokens[nr_token].type = REG;
                        nr_token++;
                        break;
                    case '+':
                        strncpy(tokens[nr_token].str, substr_start, substr_len);
                        tokens[nr_token].str[substr_len] = '\0';
                        tokens[nr_token++].type = '+';
                        break;
                    case '-':
                        strncpy(tokens[nr_token].str, substr_start, substr_len);
                        tokens[nr_token].str[substr_len] = '\0';
                        tokens[nr_token++].type = '-';
                        break;
                    case '*':
                        strncpy(tokens[nr_token].str, substr_start, substr_len);
                        tokens[nr_token].str[substr_len] = '\0';
                        tokens[nr_token++].type = '*';
                        break;
                    case '/':
                        strncpy(tokens[nr_token].str, substr_start, substr_len);
                        tokens[nr_token].str[substr_len] = '\0';
                        tokens[nr_token++].type = '/';
                        break;
                    case '(':
                        strncpy(tokens[nr_token].str, substr_start, substr_len);
                        tokens[nr_token].str[substr_len] = '\0';
                        tokens[nr_token++].type = '(';
                        break;
                    case ')':
                        strncpy(tokens[nr_token].str, substr_start, substr_len);
                        tokens[nr_token].str[substr_len] = '\0';
                        tokens[nr_token++].type = ')';
                        break;
                    default:
                        Log("Unknown token!");
                        break;
                }
                // 找到 token ,跳出循环
                break;
            }
        }

        // 子串不匹配 i 才会等于 NR_REGEX
        if (i == NR_REGEX) {
            printf("no match at position %d\n%s\n%*.s^\n", position, e,
                   position, "");
            return false;
        }
    }

    return true;
}
