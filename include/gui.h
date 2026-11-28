#ifndef MEMSCOPE_GUI_H
#define MEMSCOPE_GUI_H

/* A1 input selection and A5 result display. GTK 3. */

#include "analyzer_core.h"

#include <stddef.h>

/* A5 input: analysis output prepared by main. Symbols are sorted and
 * owned by main; they stay valid until the next analyze call. */
typedef struct {
    analysis_result   result;
    const elf_symbol *symbols;
    size_t            symbol_count;
} gui_view;

/* Runs A2..A4 for the selected .elf path and MCU index. Returns 0 and fills
 * view on success; returns nonzero and writes a message to err otherwise. */
typedef int (*gui_analyze_fn)(void *user, const char *elf_path,
                              size_t mcu_index, gui_view *view,
                              char *err, size_t err_len);

typedef struct {
    const char *const *mcu_names; /* combo box entries */
    size_t             mcu_count;
    gui_analyze_fn     analyze;
    void              *user;
    const char        *initial_elf; /* optional preselected firmware path */
    const char        *initial_mcu; /* optional preselected model name */
    int                smoke_test;  /* build window, then exit at once */
} gui_config;

/* Smoke test exit code without a display; ctest reports it as skipped. */
#define GUI_SKIP_NO_DISPLAY 77

/* Initializes GTK and runs the main window. Returns process exit code. */
int gui_run(int argc, char **argv, const gui_config *cfg);

#endif /* MEMSCOPE_GUI_H */
