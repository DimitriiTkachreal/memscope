#ifndef MEMSCOPE_MCU_DB_H
#define MEMSCOPE_MCU_DB_H

/* A3: MCU memory limits database loaded from CSV
 * with header "vendor,model,flash_kb,ram_kb". */

#include <stddef.h>
#include <stdint.h>

#define MCU_FIELD_MAX 48

typedef enum {
    MCU_DB_OK = 0,
    MCU_DB_ERR_OPEN,      /* file cannot be opened or read */
    MCU_DB_ERR_PARSE,     /* malformed header or data line */
    MCU_DB_ERR_NOT_FOUND, /* model is not in the database */
    MCU_DB_ERR_NOMEM      /* allocation failed */
} mcu_db_status;

typedef struct {
    char     vendor[MCU_FIELD_MAX];
    char     model[MCU_FIELD_MAX];
    uint32_t flash_bytes;
    uint32_t ram_bytes;
} mcu_info;

typedef struct mcu_db {
    mcu_info *items;
    size_t    count;
} mcu_db;

/* Loads CSV at path into db. On MCU_DB_ERR_PARSE, *err_line receives the
 * 1-based line number if err_line is not NULL. On error db is left empty. */
mcu_db_status mcu_db_load(const char *path, mcu_db *db, size_t *err_line);

/* Finds model by name, case-insensitive. */
mcu_db_status mcu_db_find(const mcu_db *db, const char *model,
                          const mcu_info **out);

/* Number of entries, for GUI list building. */
size_t mcu_db_count(const mcu_db *db);

/* Entry at index, or NULL if index is out of range. */
const mcu_info *mcu_db_get(const mcu_db *db, size_t index);

/* Releases memory owned by db and resets it. */
void mcu_db_free(mcu_db *db);

/* Returns a static description of status. */
const char *mcu_db_status_str(mcu_db_status status);

#endif /* MEMSCOPE_MCU_DB_H */
