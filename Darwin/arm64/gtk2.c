#include "loader.h"
#include "editor.h"

#include <gtk/gtk.h>
#include <stdio.h>

typedef struct {
    BbLoader *loader;
    GtkEntry *module;
    GtkEntry *command;
    GtkLabel *status;
} Launcher;

static void run_command(GtkWidget *widget, gpointer data)
{
    (void)widget;
    Launcher *app = data;
    const char *module = gtk_entry_get_text(app->module);
    const char *command = gtk_entry_get_text(app->command);
    int result;
    if (bb_loader_call(app->loader, module, command, &result)) {
        char status[64];
        snprintf(status, sizeof status, "Command returned %d", result);
        gtk_label_set_text(app->status, status);
    } else {
        gtk_label_set_text(app->status, bb_loader_error(app->loader));
    }
}

static void unload_module(GtkWidget *widget, gpointer data)
{
    (void)widget;
    Launcher *app = data;
    const char *module = gtk_entry_get_text(app->module);
    if (bb_loader_unload(app->loader, module)) {
        gtk_label_set_text(app->status, "Module unloaded");
    } else {
        gtk_label_set_text(app->status, bb_loader_error(app->loader));
    }
}

static GtkEntry *add_entry(GtkWidget *table, unsigned row, const gchar *prompt)
{
    GtkWidget *label = gtk_label_new_with_mnemonic(prompt);
    GtkWidget *entry = gtk_entry_new();
    gtk_misc_set_alignment(GTK_MISC(label), 0, 0.5);
    gtk_label_set_mnemonic_widget(GTK_LABEL(label), entry);
    gtk_entry_set_activates_default(GTK_ENTRY(entry), TRUE);
    gtk_table_attach(GTK_TABLE(table), label, 0, 1, row, row + 1,
                     GTK_FILL, GTK_FILL, 0, 0);
    gtk_table_attach(GTK_TABLE(table), entry, 1, 2, row, row + 1,
                     GTK_EXPAND | GTK_FILL, GTK_FILL, 0, 0);
    return GTK_ENTRY(entry);
}

static void open_document(GtkWidget *widget, gpointer data)
{
    (void)widget;
    bb_editor_choose(GTK_WINDOW(data));
}

static gboolean confirm_exit(GtkWidget *widget, GdkEvent *event, gpointer data)
{
    (void)widget;
    (void)event;
    (void)data;
    return !bb_editor_close_all();
}

static void close_window(GtkWidget *widget, gpointer data)
{
    (void)widget;
    (void)data;
    gtk_main_quit();
}

int main(int argc, char **argv)
{
    if (!gtk_init_check(&argc, &argv)) {
        fputs("Could not initialize the GTK 2 display\n", stderr);
        return 1;
    }
    if (argc < 2) {
        fprintf(stderr, "Usage: %s module-directory [document.odc ...]\n", argv[0]);
        return 1;
    }
    BbLoader *loader = bb_loader_create(argv[1]);
    if (!loader) {
        perror(argv[1]);
        return 1;
    }
    GtkWidget *window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(window), "BBCP Module Launcher");
    gtk_window_set_default_size(GTK_WINDOW(window), 420, 160);
    gtk_container_set_border_width(GTK_CONTAINER(window), 12);
    g_signal_connect(window, "delete-event", G_CALLBACK(confirm_exit), NULL);
    g_signal_connect(window, "destroy", G_CALLBACK(close_window), NULL);

    GtkWidget *box = gtk_vbox_new(FALSE, 8);
    gtk_container_add(GTK_CONTAINER(window), box);
    GtkWidget *table = gtk_table_new(2, 2, FALSE);
    gtk_table_set_row_spacings(GTK_TABLE(table), 8);
    gtk_table_set_col_spacings(GTK_TABLE(table), 12);
    gtk_box_pack_start(GTK_BOX(box), table, FALSE, FALSE, 0);

    Launcher app = { .loader = loader };
    app.module = add_entry(table, 0, "_Module");
    app.command = add_entry(table, 1, "_Command");
    gtk_entry_set_text(app.command, "Main");

    GtkWidget *actions = gtk_hbox_new(FALSE, 8);
    gtk_box_pack_start(GTK_BOX(box), actions, FALSE, FALSE, 0);
    GtkWidget *run = gtk_button_new_with_mnemonic("_Run");
    gtk_widget_set_can_default(run, TRUE);
    gtk_box_pack_start(GTK_BOX(actions), run, TRUE, TRUE, 0);
    gtk_widget_grab_default(run);
    g_signal_connect(run, "clicked", G_CALLBACK(run_command), &app);
    GtkWidget *unload = gtk_button_new_with_mnemonic("_Unload");
    gtk_box_pack_start(GTK_BOX(actions), unload, TRUE, TRUE, 0);
    g_signal_connect(unload, "clicked", G_CALLBACK(unload_module), &app);

    GtkWidget *open = gtk_button_new_with_mnemonic("_Open Document…");
    gtk_box_pack_start(GTK_BOX(box), open, FALSE, FALSE, 0);
    g_signal_connect(open, "clicked", G_CALLBACK(open_document), window);

    GtkWidget *status = gtk_label_new("");
    app.status = GTK_LABEL(status);
    gtk_label_set_selectable(app.status, TRUE);
    gtk_label_set_line_wrap(app.status, TRUE);
    gtk_box_pack_start(GTK_BOX(box), status, TRUE, TRUE, 0);

    gtk_widget_show_all(window);
    for (int i = 2; i < argc; ++i) {
        bb_editor_open(GTK_WINDOW(window), argv[i]);
    }
    gtk_main();
    bb_loader_destroy(loader);
    return 0;
}
