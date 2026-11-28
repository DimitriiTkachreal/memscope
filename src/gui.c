#include "gui.h"

#include <gtk/gtk.h>
#include <string.h>

#define ERR_LEN    256
#define CHART_SIZE 260

enum {
    COL_NAME,
    COL_TYPE,
    COL_ADDR,
    COL_SIZE,
    COL_COUNT
};

typedef struct {
    const gui_config *cfg;
    GtkWidget        *window;
    GtkWidget        *chooser;
    GtkWidget        *combo;
    GtkWidget        *status;
    GtkWidget        *flash_area;
    GtkWidget        *ram_area;
    GtkListStore     *symbols;
    gui_view          view;
    int               has_view;
    int               use_initial_elf;
} gui_state;

/* A5: pie chart of used versus free memory, red above the threshold. */
static void draw_pie(cairo_t *cr, int width, int height, const char *title,
                     const mem_usage *u)
{
    double cx = width / 2.0;
    double cy = height / 2.0 + 10.0;
    double r  = MIN(width, height) / 2.0 - 30.0;
    double fraction = 0.0;
    double start = -G_PI / 2.0;
    char   text[96];

    if (r < 10.0) {
        return;
    }
    if (u != NULL) {
        fraction = CLAMP(u->percent / 100.0, 0.0, 1.0);
    }

    /* Free part. */
    cairo_set_source_rgb(cr, 0.85, 0.87, 0.89);
    cairo_arc(cr, cx, cy, r, 0.0, 2.0 * G_PI);
    cairo_fill(cr);

    /* Used part. */
    if (fraction > 0.0) {
        if (u->warning) {
            cairo_set_source_rgb(cr, 0.84, 0.16, 0.16);
        } else {
            cairo_set_source_rgb(cr, 0.20, 0.46, 0.80);
        }
        cairo_move_to(cr, cx, cy);
        cairo_arc(cr, cx, cy, r, start, start + fraction * 2.0 * G_PI);
        cairo_close_path(cr);
        cairo_fill(cr);
    }

    cairo_set_source_rgb(cr, 0.10, 0.10, 0.10);
    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL,
                           CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 14.0);
    if (u != NULL) {
        g_snprintf(text, sizeof(text), "%s: %.1f %%  (%" G_GUINT64_FORMAT
                   " / %u B)", title, u->percent, (guint64)u->used,
                   (unsigned)u->limit);
    } else {
        g_snprintf(text, sizeof(text), "%s: no data", title);
    }
    cairo_move_to(cr, 8.0, 18.0);
    cairo_show_text(cr, text);
}

static gboolean on_draw_flash(GtkWidget *w, cairo_t *cr, gpointer data)
{
    gui_state *st = data;

    draw_pie(cr, gtk_widget_get_allocated_width(w),
             gtk_widget_get_allocated_height(w), "Flash",
             st->has_view ? &st->view.result.flash : NULL);
    return FALSE;
}

static gboolean on_draw_ram(GtkWidget *w, cairo_t *cr, gpointer data)
{
    gui_state *st = data;

    draw_pie(cr, gtk_widget_get_allocated_width(w),
             gtk_widget_get_allocated_height(w), "RAM",
             st->has_view ? &st->view.result.ram : NULL);
    return FALSE;
}

static GtkWidget *build_chart(gui_state *st, GCallback draw_cb)
{
    GtkWidget *area = gtk_drawing_area_new();

    gtk_widget_set_size_request(area, CHART_SIZE, CHART_SIZE);
    g_signal_connect(area, "draw", draw_cb, st);
    return area;
}

/* A5: fills the table from symbols already sorted by analyzer_core. */
static void fill_symbols(gui_state *st)
{
    size_t i;

    gtk_list_store_clear(st->symbols);
    if (!st->has_view) {
        return;
    }
    for (i = 0; i < st->view.symbol_count; i++) {
        const elf_symbol *s = &st->view.symbols[i];
        char              addr[16];

        g_snprintf(addr, sizeof(addr), "0x%08X", (unsigned)s->addr);
        gtk_list_store_insert_with_values(st->symbols, NULL, -1,
            COL_NAME, s->name,
            COL_TYPE, s->type == ELF_SYM_FUNC ? "function" : "object",
            COL_ADDR, addr,
            COL_SIZE, (guint)s->size,
            -1);
    }
}

static void add_column(GtkWidget *view, const char *title, int col,
                       gfloat xalign)
{
    GtkCellRenderer   *cell = gtk_cell_renderer_text_new();
    GtkTreeViewColumn *column;

    g_object_set(cell, "xalign", xalign, NULL);
    column = gtk_tree_view_column_new_with_attributes(title, cell, "text",
                                                      col, NULL);
    gtk_tree_view_column_set_sort_column_id(column, col);
    gtk_tree_view_column_set_resizable(column, TRUE);
    gtk_tree_view_append_column(GTK_TREE_VIEW(view), column);
}

static GtkWidget *build_symbol_table(gui_state *st)
{
    GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
    GtkWidget *view;

    st->symbols = gtk_list_store_new(COL_COUNT, G_TYPE_STRING, G_TYPE_STRING,
                                     G_TYPE_STRING, G_TYPE_UINT);
    /* Default order: size descending, as produced by analyzer_core. */
    gtk_tree_sortable_set_sort_column_id(GTK_TREE_SORTABLE(st->symbols),
                                         COL_SIZE, GTK_SORT_DESCENDING);

    view = gtk_tree_view_new_with_model(GTK_TREE_MODEL(st->symbols));
    g_object_unref(st->symbols); /* view holds the reference */
    add_column(view, "Symbol", COL_NAME, 0.0f);
    add_column(view, "Type", COL_TYPE, 0.0f);
    add_column(view, "Address", COL_ADDR, 0.0f);
    add_column(view, "Size, B", COL_SIZE, 1.0f);

    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll),
                                   GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_container_add(GTK_CONTAINER(scroll), view);
    return scroll;
}

static void show_error(gui_state *st, const char *path, const char *msg)
{
    GtkWidget *dialog;
    gchar     *name = g_path_get_basename(path);

    dialog = gtk_message_dialog_new(GTK_WINDOW(st->window),
                                    GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
                                    GTK_MESSAGE_ERROR, GTK_BUTTONS_CLOSE,
                                    "Cannot analyze %s", name);
    gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(dialog),
                                             "%s", msg);
    gtk_window_set_title(GTK_WINDOW(dialog), "MemScope error");
    gtk_dialog_run(GTK_DIALOG(dialog));
    gtk_widget_destroy(dialog);
    g_free(name);
}

/* A1: runs analysis once both the file and the MCU are selected. */
static void on_input_changed(GtkWidget *widget, gpointer data)
{
    gui_state *st = data;
    gchar     *path;
    gint       mcu;
    char       err[ERR_LEN] = "";

    (void)widget;
    path =gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(st->chooser));
    if (path == NULL && st->use_initial_elf) {
        /* Chooser may not report a preselected file synchronously. */
        path = g_strdup(st->cfg->initial_elf);
    }
    mcu  = gtk_combo_box_get_active(GTK_COMBO_BOX(st->combo));
    if (path == NULL || mcu < 0) {
        g_free(path);
        return;
    }

    st->has_view = st->cfg->analyze(st->cfg->user, path, (size_t)mcu,
                                    &st->view, err, sizeof(err)) == 0;
    gtk_label_set_text(GTK_LABEL(st->status), st->has_view ? "" : err);
    gtk_widget_queue_draw(st->flash_area);
    gtk_widget_queue_draw(st->ram_area);
    fill_symbols(st);
    if (!st->has_view) {
        show_error(st, path, err);
    }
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
    GtkWidget *charts = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);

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
    st->flash_area = build_chart(st, G_CALLBACK(on_draw_flash));
    st->ram_area   = build_chart(st, G_CALLBACK(on_draw_ram));
    gtk_box_pack_start(GTK_BOX(charts), st->flash_area, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(charts), st->ram_area, TRUE, TRUE, 0);

    gtk_box_pack_start(GTK_BOX(vbox), st->status, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), charts, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), build_symbol_table(st), TRUE, TRUE, 0);
    gtk_container_add(GTK_CONTAINER(st->window), vbox);
}

/* Applies command-line preselection after the window is shown. */
static gboolean apply_initial_input(gpointer data)
{
    gui_state *st = data;
    size_t     i;

    if (st->cfg->initial_mcu != NULL) {
        for (i = 0; i < st->cfg->mcu_count; i++) {
            if (g_ascii_strcasecmp(st->cfg->mcu_names[i],
                                   st->cfg->initial_mcu) == 0) {
                gtk_combo_box_set_active(GTK_COMBO_BOX(st->combo), (gint)i);
                break;
            }
        }
    }
    if (st->cfg->initial_elf != NULL) {
        gtk_file_chooser_set_filename(GTK_FILE_CHOOSER(st->chooser),
                                      st->cfg->initial_elf);
        st->use_initial_elf = 1;
        on_input_changed(st->chooser, st);
    }
    return G_SOURCE_REMOVE;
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
        return cfg->smoke_test ? GUI_SKIP_NO_DISPLAY : 1;
    }
    memset(&st, 0, sizeof(st));
    st.cfg = cfg;

    build_window(&st);
    gtk_widget_show_all(st.window);
    if (cfg->initial_elf != NULL || cfg->initial_mcu != NULL) {
        g_idle_add(apply_initial_input, &st);
    }
    if (cfg->smoke_test) {
        g_timeout_add(200, quit_smoke_test, NULL);
    }
    gtk_main();
    return 0;
}
