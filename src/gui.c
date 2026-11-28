#include "gui.h"

#include <gtk/gtk.h>
#include <string.h>

#define ERR_LEN 256

typedef struct {
    const gui_config *cfg;
    GtkWidget        *window;
    GtkWidget        *chooser;
    GtkWidget        *combo;
    GtkWidget        *status;
    gui_view          view;
    int               has_view;
} gui_state;

/* A1: runs analysis once both the file and the MCU are selected. */
static void on_input_changed(GtkWidget *widget, gpointer data)
{
    gui_state *st = data;
    gchar     *path;
    gint       mcu;
    char       err[ERR_LEN] = "";

    (void)widget;
    path = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(st->chooser));
    mcu  = gtk_combo_box_get_active(GTK_COMBO_BOX(st->combo));
    if (path == NULL || mcu < 0) {
        g_free(path);
        return;
    }

    st->has_view = st->cfg->analyze(st->cfg->user, path, (size_t)mcu,
                                    &st->view, err, sizeof(err)) == 0;
    gtk_label_set_text(GTK_LABEL(st->status), st->has_view ? "" : err);
    g_free(path);
}

static GtkWidget *build_chooser(gui_state *st)
{
    GtkWidget     *chooser;
    GtkFileFilter *elf_filter = gtk_file_filter_new();
    GtkFileFilter *all_filter = gtk_file_filter_new();

    chooser = gtk_file_chooser_button_new("Select firmware",
                                          GTK_FILE_CHOOSER_ACTION_OPEN);
    gtk_file_filter_set_name(elf_filter, "ELF firmware (*.elf)");
    gtk_file_filter_add_pattern(elf_filter, "*.elf");
    gtk_file_filter_set_name(all_filter, "All files");
    gtk_file_filter_add_pattern(all_filter, "*");
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(chooser), elf_filter);
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(chooser), all_filter);
    g_signal_connect(chooser, "file-set", G_CALLBACK(on_input_changed), st);
    return chooser;
}

static GtkWidget *build_combo(gui_state *st)
{
    GtkWidget *combo = gtk_combo_box_text_new();
    size_t     i;

    for (i = 0; i < st->cfg->mcu_count; i++) {
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo),
                                       st->cfg->mcu_names[i]);
    }
    g_signal_connect(combo, "changed", G_CALLBACK(on_input_changed), st);
    return combo;
}

static void build_window(gui_state *st)
{
    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    GtkWidget *input = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);

    st->window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(st->window), "MemScope");
    gtk_window_set_default_size(GTK_WINDOW(st->window), 820, 640);
    gtk_container_set_border_width(GTK_CONTAINER(st->window), 10);
    g_signal_connect(st->window, "destroy", G_CALLBACK(gtk_main_quit), NULL);

    st->chooser = build_chooser(st);
    st->combo   = build_combo(st);
    st->status  = gtk_label_new("Select an .elf file and an MCU");

    gtk_box_pack_start(GTK_BOX(input), gtk_label_new("Firmware:"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(input), st->chooser, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(input), gtk_label_new("MCU:"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(input), st->combo, FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(vbox), input, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), st->status, FALSE, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(st->window), vbox);
}

static gboolean quit_smoke_test(gpointer data)
{
    (void)data;
    gtk_main_quit();
    return G_SOURCE_REMOVE;
}

int gui_run(int argc, char **argv, const gui_config *cfg)
{
    gui_state st;

    if (!gtk_init_check(&argc, &argv)) {
        g_printerr("memscope: cannot open display\n");
        return 1;
    }
    memset(&st, 0, sizeof(st));
    st.cfg = cfg;

    build_window(&st);
    gtk_widget_show_all(st.window);
    if (cfg->smoke_test) {
        g_timeout_add(200, quit_smoke_test, NULL);
    }
    gtk_main();
    return 0;
}
