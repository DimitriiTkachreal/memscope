/* Checks usage math, the 90 % warning threshold and symbol ordering. */

#include "analyzer_core.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int failures;

static void check(int cond, const char *what)
{
    if (cond) {
        printf("ok   %s\n", what);
    } else {
        fprintf(stderr, "FAIL %s\n", what);
        failures++;
    }
}

static int near(double a, double b)
{
    return fabs(a - b) < 1e-9;
}

static void test_usage(void)
{
    elf_section_sizes s = {1000u, 100u, 400u, 200u}; /* text data bss rodata */
    analysis_result   r;

    check(analyzer_run(&s, 1400u, 1000u, &r) == ANALYZER_OK, "run returns OK");
    check(r.flash.used == 1300u, "flash_used = text + rodata + data = 1300");
    check(r.ram.used == 500u, "ram_used = data + bss = 500");
    check(near(r.flash.percent, 1300.0 * 100.0 / 1400.0), "flash percent 92.86");
    check(near(r.ram.percent, 50.0), "ram percent 50.00");
    check(r.flash.warning, "flash 92.86 % sets warning");
    check(!r.ram.warning, "ram 50 % no warning");
}

static void test_threshold(void)
{
    elf_section_sizes s;
    analysis_result   r;

    memset(&s, 0, sizeof(s));
    s.text = 900u;
    s.bss  = 901u;
    analyzer_run(&s, 1000u, 1000u, &r);
    check(!r.flash.warning, "exactly 90.0 % no warning");
    check(r.ram.warning, "90.1 % sets warning");

    s.text = 1200u;
    analyzer_run(&s, 1000u, 1000u, &r);
    check(r.flash.warning && near(r.flash.percent, 120.0), "overflow 120 % sets warning");
}

static void test_zero_limit(void)
{
    elf_section_sizes s = {1u, 1u, 1u, 1u};
    analysis_result   r;

    check(analyzer_run(&s, 0u, 1024u, &r) == ANALYZER_ERR_LIMIT, "zero Flash limit -> error");
    check(analyzer_run(&s, 1024u, 0u, &r) == ANALYZER_ERR_LIMIT, "zero RAM limit -> error");
}

static void test_sort(void)
{
    elf_symbol syms[] = {
        {"small", 0x100u, 4u, ELF_SYM_OBJECT},
        {"big", 0x200u, 512u, ELF_SYM_OBJECT},
        {"func_b", 0x300u, 64u, ELF_SYM_FUNC},
        {"func_a", 0x400u, 64u, ELF_SYM_FUNC},
        {"zero", 0x500u, 0u, ELF_SYM_OBJECT},
    };
    static const char *expected[] = {"big", "func_a", "func_b", "small", "zero"};
    size_t i;
    int    ordered = 1;

    analyzer_sort_symbols(syms, sizeof(syms) / sizeof(syms[0]));
    for (i = 0; i < sizeof(syms) / sizeof(syms[0]); i++) {
        if (strcmp(syms[i].name, expected[i]) != 0) {
            ordered = 0;
        }
    }
    check(ordered, "symbols sorted by size desc, ties by name");
    analyzer_sort_symbols(NULL, 0);
    check(1, "sort accepts empty input");
}

int main(void)
{
    test_usage();
    test_threshold();
    test_zero_limit();
    test_sort();
    return failures == 0 ? 0 : 1;
}
