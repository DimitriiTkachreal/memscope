#include "mcu_db.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LINE_MAX_LEN 256
#define FIELD_COUNT  4

static const char csv_header[] = "vendor,model,flash_kb,ram_kb";

/* Strips leading and trailing whitespace in place. */
static char *trim(char *s)
{
    char *end;

    while (isspace((unsigned char)*s)) {
        s++;
    }
    end = s + strlen(s);
    while (end > s && isspace((unsigned char)end[-1])) {
        end--;
    }
    *end = '\0';
    return s;
}

/* Splits line on commas into exactly FIELD_COUNT trimmed fields. */
static int split_fields(char *line, char *fields[FIELD_COUNT])
{
    int   n = 0;
    char *p = line;

    for (;;) {
        char *comma = strchr(p, ',');

        if (n == FIELD_COUNT) {
            return 0;
        }
        if (comma != NULL) {
            *comma = '\0';
        }
        fields[n++] = trim(p);
        if (comma == NULL) {
            break;
        }
        p = comma + 1;
    }
    return n == FIELD_COUNT;
}

/* Parses positive KiB count and converts to bytes without overflow. */
static int parse_kb(const char *s, uint32_t *bytes)
{
    char         *end;
    unsigned long kb;

    if (!isdigit((unsigned char)s[0])) {
        return 0;
    }
    errno = 0;
    kb = strtoul(s, &end, 10);
    if (errno != 0 || *end != '\0' || kb == 0 || kb > UINT32_MAX / 1024u) {
        return 0;
    }
    *bytes = (uint32_t)kb * 1024u;
    return 1;
}

static int copy_field(char *dst, const char *src)
{
    size_t len = strlen(src);

    if (len == 0 || len >= MCU_FIELD_MAX) {
        return 0;
    }
    memcpy(dst, src, len + 1);
    return 1;
}

static int parse_entry(char *line, mcu_info *info)
{
    char *f[FIELD_COUNT];

    return split_fields(line, f) &&
           copy_field(info->vendor, f[0]) &&
           copy_field(info->model, f[1]) &&
           parse_kb(f[2], &info->flash_bytes) &&
           parse_kb(f[3], &info->ram_bytes);
}

static mcu_db_status append(mcu_db *db, size_t *cap, const mcu_info *info)
{
    if (db->count == *cap) {
        size_t    new_cap = *cap != 0 ? *cap * 2 : 8;
        mcu_info *grown = realloc(db->items, new_cap * sizeof(*grown));

        if (grown == NULL) {
            return MCU_DB_ERR_NOMEM;
        }
        db->items = grown;
        *cap = new_cap;
    }
    db->items[db->count++] = *info;
    return MCU_DB_OK;
}

mcu_db_status mcu_db_load(const char *path, mcu_db *db, size_t *err_line)
{
    FILE         *fp;
    char          buf[LINE_MAX_LEN];
    size_t        line_no = 0;
    size_t        cap = 0;
    int           header_seen = 0;
    mcu_db_status st = MCU_DB_OK;

    memset(db, 0, sizeof(*db));
    fp = fopen(path, "r");
    if (fp == NULL) {
        return MCU_DB_ERR_OPEN;
    }

    while (st == MCU_DB_OK && fgets(buf, sizeof(buf), fp) != NULL) {
        char    *line;
        mcu_info info;

        line_no++;
        if (strchr(buf, '\n') == NULL && !feof(fp)) {
            st = MCU_DB_ERR_PARSE; /* line too long */
            break;
        }
        line = trim(buf);
        if (line[0] == '\0') {
            continue;
        }
        if (!header_seen) {
            header_seen = 1;
            if (strcmp(line, csv_header) != 0) {
                st = MCU_DB_ERR_PARSE;
            }
            continue;
        }
        if (!parse_entry(line, &info)) {
            st = MCU_DB_ERR_PARSE;
            break;
        }
        st = append(db, &cap, &info);
    }

    if (st == MCU_DB_OK && ferror(fp)) {
        st = MCU_DB_ERR_OPEN;
    }
    if (st == MCU_DB_OK && !header_seen) {
        st = MCU_DB_ERR_PARSE;
    }
    fclose(fp);

    if (st != MCU_DB_OK) {
        if (st == MCU_DB_ERR_PARSE && err_line != NULL) {
            *err_line = line_no;
        }
        mcu_db_free(db);
    }
    return st;
}

/* ASCII case-insensitive equality, strcasecmp is not standard C. */
static int equals_nocase(const char *a, const char *b)
{
    while (*a != '\0' && *b != '\0') {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) {
            return 0;
        }
        a++;
        b++;
    }
    return *a == *b;
}

mcu_db_status mcu_db_find(const mcu_db *db, const char *model,
                          const mcu_info **out)
{
    size_t i;

    if (out != NULL) {
        *out = NULL;
    }
    if (db == NULL || model == NULL) {
        return MCU_DB_ERR_NOT_FOUND;
    }
    for (i = 0; i < db->count; i++) {
        if (equals_nocase(db->items[i].model, model)) {
            if (out != NULL) {
                *out = &db->items[i];
            }
            return MCU_DB_OK;
        }
    }
    return MCU_DB_ERR_NOT_FOUND;
}

size_t mcu_db_count(const mcu_db *db)
{
    return db != NULL ? db->count : 0;
}

const mcu_info *mcu_db_get(const mcu_db *db, size_t index)
{
    if (db == NULL || index >= db->count) {
        return NULL;
    }
    return &db->items[index];
}

void mcu_db_free(mcu_db *db)
{
    if (db == NULL) {
        return;
    }
    free(db->items);
    memset(db, 0, sizeof(*db));
}

const char *mcu_db_status_str(mcu_db_status status)
{
    switch (status) {
    case MCU_DB_OK:            return "OK";
    case MCU_DB_ERR_OPEN:      return "cannot open or read MCU database";
    case MCU_DB_ERR_PARSE:     return "malformed MCU database line";
    case MCU_DB_ERR_NOT_FOUND: return "MCU model not found";
    case MCU_DB_ERR_NOMEM:     return "out of memory";
    }
    return "unknown error";
}
