/* Checks MCU database loading, lookup and error codes.
 * Usage: test_mcu_db <mcu_db.csv> <malformed.csv> */

#include "mcu_db.h"

#include <stdio.h>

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

static void check_limits(const mcu_db *db, const char *model,
                         uint32_t flash_bytes, uint32_t ram_bytes)
{
    const mcu_info *info;
    mcu_db_status   st = mcu_db_find(db, model, &info);

    if (st != MCU_DB_OK) {
        fprintf(stderr, "FAIL find %s: %s\n", model, mcu_db_status_str(st));
        failures++;
        return;
    }
    if (info->flash_bytes != flash_bytes || info->ram_bytes != ram_bytes) {
        fprintf(stderr, "FAIL %s: flash %lu ram %lu, expected %lu %lu\n",
                model, (unsigned long)info->flash_bytes,
                (unsigned long)info->ram_bytes, (unsigned long)flash_bytes,
                (unsigned long)ram_bytes);
        failures++;
        return;
    }
    printf("ok   %s -> %s flash %lu B, ram %lu B\n", model, info->model,
           (unsigned long)flash_bytes, (unsigned long)ram_bytes);
}

int main(int argc, char **argv)
{
    mcu_db          db;
    const mcu_info *info;
    mcu_db_status   st;
    size_t          err_line = 0;

    if (argc != 3) {
        fprintf(stderr, "usage: %s <mcu_db.csv> <malformed.csv>\n", argv[0]);
        return 2;
    }

    st = mcu_db_load(argv[1], &db, NULL);
    if (st != MCU_DB_OK) {
        fprintf(stderr, "FAIL load: %s\n", mcu_db_status_str(st));
        return 1;
    }
    check(mcu_db_count(&db) == 6, "database holds 6 MCUs");
    check(mcu_db_get(&db, 0) != NULL, "get first entry");
    check(mcu_db_get(&db, mcu_db_count(&db)) == NULL, "get out of range");

    check_limits(&db, "STM32F103C8", 64u * 1024u, 20u * 1024u);
    check_limits(&db, "stm32f411ce", 512u * 1024u, 128u * 1024u);
    check_limits(&db, "ATmega328P", 32u * 1024u, 2u * 1024u);
    check_limits(&db, "RP2040", 2048u * 1024u, 264u * 1024u);

    st = mcu_db_find(&db, "STM32H743ZI", &info);
    check(st == MCU_DB_ERR_NOT_FOUND && info == NULL,
          "unknown model -> not found");
    mcu_db_free(&db);

    st = mcu_db_load(argv[2], &db, &err_line);
    check(st == MCU_DB_ERR_PARSE, "malformed CSV -> parse error");
    check(err_line == 3, "parse error reported on line 3");
    check(db.items == NULL && db.count == 0, "database empty after error");

    st = mcu_db_load("no_such_mcu_db.csv", &db, NULL);
    check(st == MCU_DB_ERR_OPEN, "missing file -> open error");

    return failures == 0 ? 0 : 1;
}
