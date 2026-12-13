/* Public black-box checks against the student's real lexer/evaluator. */
#include <common.h>
extern void init_monitor(int argc, char** argv);
extern word_t expr(char* input, bool* success);

int main(void) {
    char* argv[] = {"expr-driver", NULL};
    init_monitor(1, argv);
    struct {
        const char* text;
        word_t value;
    } valid[] = {
        {"0", 0},
        {"42", 42},
        {"1 + 2 * 3", 7},
        {"(1+2)*3", 9},
        {"8-3-2", 3},
        {"24 / 3 / 2", 4},
        {"((7))", 7},
        {"4294967295 + 1", (word_t)UINT32_MAX + (word_t)1},
        {"1 - 2", (word_t)-1},
    };
    const char* invalid[] = {"", "()", "1+", "(1+2", "1 2", "1/0", "1 @ 2"};
    unsigned failures = 0;
    for (size_t i = 0; i < ARRLEN(valid); i++) {
        char input[256];
        snprintf(input, sizeof(input), "%s", valid[i].text);
        bool success = false;
        word_t actual = expr(input, &success);
        if (!success || actual != valid[i].value) {
            fprintf(stderr,
                    "FAIL expr '%s': success=%d, actual=" FMT_WORD
                    " expected=" FMT_WORD "\n",
                    valid[i].text, success, actual, valid[i].value);
            failures++;
        }
    }
    for (size_t i = 0; i < ARRLEN(invalid); i++) {
        char input[256];
        snprintf(input, sizeof(input), "%s", invalid[i]);
        bool success = true;
        expr(input, &success);
        if (success) {
            fprintf(stderr, "FAIL accepted invalid expression '%s'\n", input);
            failures++;
        }
    }
    printf("Expression public tests: %u failures (not a completeness proof)\n",
           failures);
    return failures ? 1 : 0;
}
