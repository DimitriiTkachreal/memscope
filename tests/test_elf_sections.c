/* Checks parsed section sizes and symbols of the test firmware.
 * Usage: test_elf_sections <elf> <text> <data> <bss> <rodata>
 * Expected sizes come from arm-none-eabi-size -A. */

#include "elf_parser.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

static void check_u32(const char *what, uint32_t actual, uint32_t expected)
{
    if (actual != expected) {
        fprintf(stderr, "FAIL %s: got %lu, expected %lu\n", what,
                (unsigned long)actual, (unsigned long)expected);
        failures++;
    } else {
        printf("ok   %s = %lu\n", what, (unsigned long)actual);
    }
}

static const elf_symbol *find_symbol(const elf_image *img, const char *name)
{
    size_t i;

    for (i = 0; i < img->symbol_count; i++) {
        if (strcmp(img->symbols[i].name, name) == 0) {
            return &img->symbols[i];
        }
    }
    return NULL;
}

static void check_symbol(const elf_image *img, const char *name,
                         elf_sym_type type, uint32_t size)
{
    const elf_symbol *sym = find_symbol(img, name);

    if (sym == NULL) {
        fprintf(stderr, "FAIL symbol %s not found\n", name);
        failures++;
        return;
    }
    if (sym->type != type) {
        fprintf(stderr, "FAIL symbol %s: wrong type\n", name);
        failures++;
    }
    if (size != 0) {
        check_u32(name, sym->size, size);
    } else if (sym->size == 0) {
        fprintf(stderr, "FAIL symbol %s: zero size\n", name);
        failures++;
    } else {
        printf("ok   %s size = %lu\n", name, (unsigned long)sym->size);
    }
}

static uint32_t parse_arg(const char *s)
{
    return (uint32_t)strtoul(s, NULL, 10);
}

int main(int argc, char **argv)
{
    elf_image  img;
    elf_status st;

    if (argc != 6) {
        fprintf(stderr, "usage: %s <elf> <text> <data> <bss> <rodata>\n",
                argv[0]);
        return 2;
    }

    st = elf_load(argv[1], &img);
    if (st != ELF_OK) {
        fprintf(stderr, "FAIL elf_load: %s\n", elf_status_str(st));
        return 1;
    }

    check_u32(".text", img.sections.text, parse_arg(argv[2]));
    check_u32(".data", img.sections.data, parse_arg(argv[3]));
    check_u32(".bss", img.sections.bss, parse_arg(argv[4]));
    check_u32(".rodata", img.sections.rodata, parse_arg(argv[5]));

    check_symbol(&img, "g_rx_buffer", ELF_SYM_OBJECT, 256);
    check_symbol(&img, "g_tick_count", ELF_SYM_OBJECT, 4);
    check_symbol(&img, "g_baud_rate", ELF_SYM_OBJECT, 4);
    check_symbol(&img, "g_calibration", ELF_SYM_OBJECT, 16);
    check_symbol(&img, "g_crc_table", ELF_SYM_OBJECT, 32);
    check_symbol(&img, "compute_crc", ELF_SYM_FUNC, 0);
    check_symbol(&img, "reset_handler", ELF_SYM_FUNC, 0);

    elf_free(&img);
    return failures == 0 ? 0 : 1;
}
