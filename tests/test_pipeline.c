/* Integration test of the A2 -> A3 -> A4 chain on the ARM test firmware.
 * Usage: test_pipeline <firmware.elf> <mcu_db.csv> */

#include "analyzer_core.h"
#include "elf_parser.h"
#include "mcu_db.h"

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

/* Runs A3 + A4 for one model and checks percent values against sections. */
static void check_mcu(const elf_image *img, const mcu_db *db, const char *model)
{
    const mcu_info   *mcu;
    analysis_result   r;
    const elf_section_sizes *s = &img->sections;
    double            flash_pct;
    double            ram_pct;
    char              what[128];

    if (mcu_db_find(db, model, &mcu) != MCU_DB_OK) {
        fprintf(stderr, "FAIL %s not in database\n", model);
        failures++;
        return;
    }
    if (analyzer_run(s, mcu->flash_bytes, mcu->ram_bytes, &r) != ANALYZER_OK) {
        fprintf(stderr, "FAIL analyzer_run for %s\n", model);
        failures++;
        return;
    }
    flash_pct = (double)(s->text + s->rodata + s->data) * 100.0 / mcu->flash_bytes;
    ram_pct   = (double)(s->data + s->bss) * 100.0 / mcu->ram_bytes;

    snprintf(what, sizeof(what), "%s flash %.3f %%, ram %.3f %%, no warning",
             model, r.flash.percent, r.ram.percent);
    check(near(r.flash.percent, flash_pct) && near(r.ram.percent, ram_pct) &&
          !r.flash.warning && !r.ram.warning, what);
}

int main(int argc, char **argv)
{
    elf_image img;
    mcu_db    db;
    size_t    i;

    if (argc != 3) {
        fprintf(stderr, "usage: %s <firmware.elf> <mcu_db.csv>\n", argv[0]);
        return 2;
    }
    if (elf_load(argv[1], &img) != ELF_OK) {
        fprintf(stderr, "FAIL elf_load\n");
        return 1;
    }
    if (mcu_db_load(argv[2], &db, NULL) != MCU_DB_OK) {
        fprintf(stderr, "FAIL mcu_db_load\n");
        elf_free(&img);
        return 1;
    }

    /* Each MCU in the database. */
    for (i = 0; i < mcu_db_count(&db); i++) {
        check_mcu(&img, &db, mcu_db_get(&db, i)->model);
    }

    /* Exact values for STM32F103C8: 64 KiB Flash, 20 KiB RAM. */
    {
        analysis_result r;
        uint64_t flash_used = (uint64_t)img.sections.text + img.sections.rodata +
                              img.sections.data;
        uint64_t ram_used = (uint64_t)img.sections.data + img.sections.bss;

        analyzer_run(&img.sections, 65536u, 20480u, &r);
        check(r.flash.used == flash_used && r.flash.limit == 65536u,
              "STM32F103C8 flash used = text + rodata + data");
        check(r.ram.used == ram_used && r.ram.limit == 20480u,
              "STM32F103C8 ram used = data + bss");
    }

    analyzer_sort_symbols(img.symbols, img.symbol_count);
    check(img.symbol_count > 0 && strcmp(img.symbols[0].name, "g_rx_buffer") == 0,
          "largest symbol is g_rx_buffer");
    for (i = 1; i < img.symbol_count; i++) {
        if (img.symbols[i - 1].size < img.symbols[i].size) {
            break;
        }
    }
    check(i == img.symbol_count, "symbols sorted by size descending");

    mcu_db_free(&db);
    elf_free(&img);
    return failures == 0 ? 0 : 1;
}
