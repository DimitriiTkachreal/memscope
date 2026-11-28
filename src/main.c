#include "gui.h"

#include <stdio.h>
#include <string.h>

/* Placeholder until A2..A4 are wired in main. */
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
    gui_config cfg;

    memset(&cfg, 0, sizeof(cfg));
    cfg.analyze    = analyze_stub;
    cfg.smoke_test = argc > 1 && strcmp(argv[1], "--smoke-test") == 0;
    return gui_run(argc, argv, &cfg);
}
