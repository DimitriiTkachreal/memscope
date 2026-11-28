/* Program entry: wires A1..A5. gui runs A1 input selection and calls
 * analyze() for A2 elf_parser, A3 mcu_db, A4 analyzer_core; the result is
 * returned to gui for A5 display. */

#include "analyzer_core.h"
#include "elf_parser.h"
#include "gui.h"
#include "mcu_db.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DB_FILE_NAME "mcu_db.csv"

typedef struct {
    mcu_db       db;
    const char **mcu_names;
    elf_image    image;
} app_state;

/* Builds "<directory of argv0>/mcu_db.csv"; falls back to the current dir. */
static char *db_path_from_argv0(const char *argv0)
{
    const char *slash = strrchr(argv0, '/');
    const char *bslash = strrchr(argv0, '\\');
    size_t      dir_len;
    char       *path;

    if (bslash != NULL && (slash == NULL || bslash > slash)) {
        slash = bslash;
    }
    dir_len = slash != NULL ? (size_t)(slash - argv0) + 1 : 0;
    path = malloc(dir_len + sizeof(DB_FILE_NAME));
    if (path != NULL) {
        memcpy(path, argv0, dir_len);
        memcpy(path + dir_len, DB_FILE_NAME, sizeof(DB_FILE_NAME));
    }
    return path;
}

static char *dup_string(const char *s)
{
    size_t len = strlen(s) + 1;
    char  *copy = malloc(len);

    if (copy != NULL) {
        memcpy(copy, s, len);
    }
    return copy;
}

static int file_readable(const char *path)
{
    FILE *fp = fopen(path, "r");

    if (fp == NULL) {
        return 0;
    }
    fclose(fp);
    return 1;
}

/* Database lookup order:
 * 1. path given with --db;
 * 2. data/mcu_db.csv in the source tree, so edits apply without a rebuild;
 * 3. mcu_db.csv next to the executable, for a copied or installed binary. */
static char *choose_db_path(const char *db_arg, const char *argv0)
{
    if (db_arg != NULL) {
        return dup_string(db_arg);
    }
#ifdef MEMSCOPE_SOURCE_DB
    if (file_readable(MEMSCOPE_SOURCE_DB)) {
        return dup_string(MEMSCOPE_SOURCE_DB);
    }
#endif
    return db_path_from_argv0(argv0);
}

/* A3 setup: loads MCU limits and the model list for the GUI. */
static int load_mcu_list(app_state *app, char *path)
{
    size_t        err_line = 0;
    size_t        i;
    mcu_db_status st;

    if (path == NULL) {
        fprintf(stderr, "memscope: out of memory\n");
        return 0;
    }
    st = mcu_db_load(path, &app->db, &err_line);
    if (st != MCU_DB_OK) {
        if (st == MCU_DB_ERR_PARSE) {
            fprintf(stderr, "memscope: %s: %s, line %lu\n", path,
                    mcu_db_status_str(st), (unsigned long)err_line);
        } else {
            fprintf(stderr, "memscope: %s: %s\n", path, mcu_db_status_str(st));
        }
        free(path);
        return 0;
    }
    free(path);

    app->mcu_names = malloc((mcu_db_count(&app->db) + 1) * sizeof(*app->mcu_names));
    if (app->mcu_names == NULL) {
        fprintf(stderr, "memscope: out of memory\n");
        return 0;
    }
    for (i = 0; i < mcu_db_count(&app->db); i++) {
        app->mcu_names[i] = mcu_db_get(&app->db, i)->model;
    }
    return 1;
}

/* Called by A1 on input change: A2 parse, A3 limits, A4 analysis.
 * The parsed image is kept in app until the next call, for A5 display. */
static int analyze(void *user, const char *elf_path, size_t mcu_index,
                   gui_view *view, char *err, size_t err_len)
{
    app_state      *app = user;
    const mcu_info *mcu;
    elf_status      est;
    mcu_db_status   dst;
    analyzer_status ast;

    memset(view, 0, sizeof(*view));
    elf_free(&app->image);

    /* A2 */
    est = elf_load(elf_path, &app->image);
    if (est != ELF_OK) {
        snprintf(err, err_len, "%s", elf_status_str(est));
        return 1;
    }

    /* A3 */
    if (mcu_index >= mcu_db_count(&app->db)) {
        snprintf(err, err_len, "%s", mcu_db_status_str(MCU_DB_ERR_NOT_FOUND));
        return 1;
    }
    dst = mcu_db_find(&app->db, app->mcu_names[mcu_index], &mcu);
    if (dst != MCU_DB_OK) {
        snprintf(err, err_len, "%s", mcu_db_status_str(dst));
        return 1;
    }

    /* A4 */
    ast = analyzer_run(&app->image.sections, mcu->flash_bytes, mcu->ram_bytes,
                       &view->result);
    if (ast != ANALYZER_OK) {
        snprintf(err, err_len, "%s", analyzer_status_str(ast));
        return 1;
    }
    analyzer_sort_symbols(app->image.symbols, app->image.symbol_count);

    view->symbols      = app->image.symbols;
    view->symbol_count = app->image.symbol_count;
    return 0;
}

int main(int argc, char **argv)
{
    app_state   app;
    gui_config  cfg;
    const char *db_arg = NULL;
    int         rc;
    int         i;

    memset(&app, 0, sizeof(app));
    memset(&cfg, 0, sizeof(cfg));

    /* Usage: memscope [--smoke-test] [--db mcu_db.csv] [firmware.elf [MCU]] */
    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--smoke-test") == 0) {
            cfg.smoke_test = 1;
        } else if (strcmp(argv[i], "--db") == 0 && i + 1 < argc) {
            db_arg = argv[++i];
        } else if (cfg.initial_elf == NULL) {
            cfg.initial_elf = argv[i];
        } else if (cfg.initial_mcu == NULL) {
            cfg.initial_mcu = argv[i];
        }
    }

    if (!load_mcu_list(&app, choose_db_path(db_arg, argv[0]))) {
        free(app.mcu_names);
        mcu_db_free(&app.db);
        return 1;
    }
    cfg.mcu_names = app.mcu_names;
    cfg.mcu_count = mcu_db_count(&app.db);
    cfg.analyze   = analyze;
    cfg.user      = &app;

    rc = gui_run(argc, argv, &cfg);

    elf_free(&app.image);
    free(app.mcu_names);
    mcu_db_free(&app.db);
    return rc;
}
