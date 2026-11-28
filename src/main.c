#include "gui.h"
#include "mcu_db.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DB_FILE_NAME "mcu_db.csv"

typedef struct {
    mcu_db       db;
    const char **mcu_names;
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

/* A3 setup: loads MCU limits and the model list for the GUI. */
static int load_mcu_list(app_state *app, const char *argv0)
{
    char         *path = db_path_from_argv0(argv0);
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

/* Placeholder until A2 and A4 are wired. */
static int analyze_stub(void *user, const char *elf_path, size_t mcu_index,
                        gui_view *view, char *err, size_t err_len)
{
    (void)user;
    (void)elf_path;
    (void)mcu_index;
    (void)view;
    snprintf(err, err_len, "analysis is not connected yet");
    return 1;
}

int main(int argc, char **argv)
{
    app_state  app;
    gui_config cfg;
    int        rc;

    memset(&app, 0, sizeof(app));
    if (!load_mcu_list(&app, argv[0])) {
        mcu_db_free(&app.db);
        return 1;
    }

    memset(&cfg, 0, sizeof(cfg));
    cfg.mcu_names  = app.mcu_names;
    cfg.mcu_count  = mcu_db_count(&app.db);
    cfg.analyze    = analyze_stub;
    cfg.user       = &app;
    cfg.smoke_test = argc > 1 && strcmp(argv[1], "--smoke-test") == 0;

    rc = gui_run(argc, argv, &cfg);

    free(app.mcu_names);
    mcu_db_free(&app.db);
    return rc;
}
