/* Public input/output assertions, linked with the student's actual NEMU objects. */
#include <cpu/cpu.h>
#include <isa.h>
#include <memory/paddr.h>
#include "sdb.h"
#include "token.h"
extern void init_monitor(int, char**);
static unsigned failures;
static void expect(const char* text, word_t expected) {
    char buffer[512];
    snprintf(buffer, sizeof(buffer), "%s", text);
    bool ok = false;
    word_t value = expr(buffer, &ok);
    if (!ok || value != expected) {
        fprintf(stderr,
                "FAIL '%s': success=%d got=" FMT_WORD " expected=" FMT_WORD
                "\n",
                text, ok, value, expected);
        failures++;
    }
}
static void reject(const char* text) {
    char buffer[512];
    snprintf(buffer, sizeof(buffer), "%s", text);
    bool ok = true;
    expr(buffer, &ok);
    if (ok) {
        fprintf(stderr, "FAIL accepted '%s'\n", text);
        failures++;
    }
}
int main(int argc, char** argv) {
    if (argc != 2) return 2;
    const char* test = argv[1];
    char* args[] = {"acceptance-expr", NULL};
    init_monitor(1, args);
    if (!strcmp(test, "lexer")) {
        char text[] = "12 + 34";
        if (!make_token(text) || nr_token != 3 || strcmp(tokens[0].str, "12") ||
            tokens[1].type != '+' || strcmp(tokens[2].str, "34"))
            failures++;
    } else if (!strcmp(test, "number")) {
        expect("0", 0);
        expect("42", 42);
    } else if (!strcmp(test, "add-sub")) {
        expect("1+2", 3);
        expect("8-3-2", 3);
        expect("1-2", (word_t)-1);
    } else if (!strcmp(test, "mul-div")) {
        expect("6*7", 42);
        expect("24/3/2", 4);
    } else if (!strcmp(test, "precedence")) {
        expect("1+2*3", 7);
        expect("20-12/3+2", 18);
    } else if (!strcmp(test, "parentheses")) {
        expect("(1+2)*3", 9);
        expect("((7))", 7);
    } else if (!strcmp(test, "overflow")) {
        expect("4294967295+1", (word_t)UINT32_MAX + (word_t)1);
        expect("0-1", (word_t)-1);
    } else if (!strcmp(test, "random")) {
        uint32_t seed = 0x1c52026;
        printf("Public seed: 0x%x\n", seed);
        for (unsigned i = 0; i < 100; i++) {
            word_t values[4];
            for (unsigned j = 0; j < 4; j++) {
                seed = seed * 1664525u + 1013904223u;
                values[j] = (seed >> 16) % 20 + 1;
            }
            char input[128];
            snprintf(input, sizeof(input), "((%u+%u)*%u)-%u",
                     (unsigned)values[0], (unsigned)values[1],
                     (unsigned)values[2], (unsigned)values[3]);
            expect(input, (values[0] + values[1]) * values[2] - values[3]);
        }
    } else if (!strcmp(test, "invalid")) {
        reject("");
        reject("()");
        reject("1+");
        reject("(1+2");
        reject("1 2");
        reject("1 @ 2");
    } else if (!strcmp(test, "divide-zero")) {
        reject("1/0");
        reject("2/(1-1)");
    } else if (!strcmp(test, "hex")) {
        expect("0x10+2", 18);
        expect("0xff", 255);
    } else if (!strcmp(test, "unary")) {
        expect("-1", (word_t)-1);
        expect("-(1+2)", (word_t)-3);
        expect("1*-2", (word_t)-2);
    } else if (!strcmp(test, "register")) {
        cpu.pc = CONFIG_MBASE + 0x40;
        expect("$pc", cpu.pc);
        expect("$pc+4", cpu.pc + 4);
        reject("$nonexistent");
    } else if (!strcmp(test, "dereference")) {
        paddr_write(CONFIG_MBASE, 4, 0x12345678);
        char text[80];
        snprintf(text, sizeof(text), "*0x%llx",
                 (unsigned long long)CONFIG_MBASE);
        expect(text, 0x12345678);
    } else if (!strcmp(test, "logic")) {
        expect("1==1", 1);
        expect("1!=1", 0);
        expect("1&&0", 0);
        expect("1+2==3&&4!=5", 1);
    } else if (!strcmp(test, "short-circuit")) {
        expect("0 && (1/0)", 0);
    } else
        return 2;
    if (failures) {
        fprintf(stderr, "%u assertion(s) failed\n", failures);
        return 1;
    }
    puts("ACCEPTANCE_OK");
    return 0;
}
