#include "gui.h"

#include <gtk/gtk.h>

int gui_run(int argc, char **argv)
{
    if (!gtk_init_check(&argc, &argv)) {
        return 1;
    }
    return 0;
}
