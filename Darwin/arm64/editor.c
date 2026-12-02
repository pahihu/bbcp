#include "editor.h"
#include "odc.h"

#include <gdk/gdkkeysyms.h>

typedef struct {
    GtkWindow *window;
    GtkTextBuffer *buffer;
    GtkTextView *view;
    BbOdc *doc;
    char *path;
} Editor;

static GList *editors;

static void message(GtkWindow *parent, const char *title, const char *detail)
{
    GtkWidget *dialog = gtk_message_dialog_new(parent, GTK_DIALOG_DESTROY_WITH_PARENT,
        GTK_MESSAGE_ERROR, GTK_BUTTONS_CLOSE, "%s", title);
    gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(dialog), "%s", detail);
    gtk_dialog_run(GTK_DIALOG(dialog));
    gtk_widget_destroy(dialog);
}

static void title(GtkTextBuffer *buffer, gpointer data)
{
    Editor *editor = data;
    gchar *name = g_filename_display_basename(editor->path);
    gchar *caption = g_strdup_printf("%s%s · BlackBox Document",
        gtk_text_buffer_get_modified(buffer) ? "*" : "", name);
    gtk_window_set_title(editor->window, caption);
    g_free(caption);
    g_free(name);
}

static gboolean save(Editor *editor, gboolean new_path)
{
    if (!bb_odc_editable(editor->doc)) {
        return FALSE;
    }
    char *path = g_strdup(editor->path);
    if (new_path) {
        GtkWidget *dialog = gtk_file_chooser_dialog_new("Save BlackBox Document", editor->window,
            GTK_FILE_CHOOSER_ACTION_SAVE, GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL,
            GTK_STOCK_SAVE, GTK_RESPONSE_ACCEPT, NULL);
        GtkFileChooser *chooser = GTK_FILE_CHOOSER(dialog);
        gtk_file_chooser_set_do_overwrite_confirmation(chooser, TRUE);
        gtk_file_chooser_set_filename(chooser, path);
        g_free(path);
        path = NULL;
        if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT) {
            path = gtk_file_chooser_get_filename(chooser);
        }
        gtk_widget_destroy(dialog);
        if (!path) {
            return FALSE;
        }
    }

    GtkTextIter begin, end;
    gtk_text_buffer_get_bounds(editor->buffer, &begin, &end);
    char *text = gtk_text_buffer_get_text(editor->buffer, &begin, &end, TRUE);
    GError *error = NULL;
    gboolean ok = bb_odc_save(editor->doc, path, text, &error);
    if (ok) {
        BbOdc *saved = bb_odc_open(path, &error);
        if (saved) {
            bb_odc_free(editor->doc);
            editor->doc = saved;
            g_free(editor->path);
            editor->path = g_strdup(path);
            gtk_text_buffer_set_modified(editor->buffer, FALSE);
            title(editor->buffer, editor);
        } else {
            ok = FALSE;
        }
    }
    if (!ok) {
        message(editor->window, "Could not save the document", error->message);
        g_error_free(error);
    }
    g_free(text);
    g_free(path);
    return ok;
}

static void save_current(GtkWidget *widget, gpointer data)
{
    (void)widget;
    save(data, FALSE);
}

static void save_as(GtkWidget *widget, gpointer data)
{
    (void)widget;
    save(data, TRUE);
}

static gboolean confirm_close(Editor *editor)
{
    if (!gtk_text_buffer_get_modified(editor->buffer)) {
        return TRUE;
    }
    GtkWidget *dialog = gtk_message_dialog_new(editor->window, GTK_DIALOG_DESTROY_WITH_PARENT,
        GTK_MESSAGE_QUESTION, GTK_BUTTONS_NONE, "Save changes to this document?");
    gtk_dialog_add_buttons(GTK_DIALOG(dialog), "_Discard", GTK_RESPONSE_REJECT,
        GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL, GTK_STOCK_SAVE, GTK_RESPONSE_ACCEPT, NULL);
    gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_ACCEPT);
    gint action = gtk_dialog_run(GTK_DIALOG(dialog));
    gtk_widget_destroy(dialog);
    return action == GTK_RESPONSE_REJECT ||
           (action == GTK_RESPONSE_ACCEPT && save(editor, FALSE));
}

static gboolean close_window(GtkWidget *widget, GdkEvent *event, gpointer data)
{
    (void)widget;
    (void)event;
    return !confirm_close(data);
}

static void close_menu(GtkWidget *widget, gpointer data)
{
    (void)widget;
    Editor *editor = data;
    if (confirm_close(editor)) {
        gtk_widget_destroy(GTK_WIDGET(editor->window));
    }
}

static void editor_destroy(GtkWidget *window, gpointer data)
{
    (void)window;
    Editor *editor = data;
    editors = g_list_remove(editors, editor);
    g_signal_handlers_disconnect_by_data(editor->buffer, editor);
    g_object_unref(editor->buffer);
    bb_odc_free(editor->doc);
    g_free(editor->path);
    g_free(editor);
}

gboolean bb_editor_close_all(void)
{
    for (GList *item = editors; item; item = item->next) {
        if (!confirm_close(item->data)) {
            return FALSE;
        }
    }
    while (editors) {
        Editor *editor = editors->data;
        gtk_widget_destroy(GTK_WIDGET(editor->window));
    }
    return TRUE;
}

static void find(GtkWidget *widget, gpointer data)
{
    (void)widget;
    Editor *editor = data;
    GtkWidget *dialog = gtk_dialog_new_with_buttons("Find Text", editor->window,
        GTK_DIALOG_DESTROY_WITH_PARENT, GTK_STOCK_CLOSE, GTK_RESPONSE_CLOSE,
        "_Find Next", GTK_RESPONSE_ACCEPT, NULL);
    gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_ACCEPT);
    GtkWidget *box = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
    GtkWidget *entry = gtk_entry_new();
    GtkWidget *status = gtk_label_new("");
    gtk_entry_set_activates_default(GTK_ENTRY(entry), TRUE);
    gtk_box_pack_start(GTK_BOX(box), entry, FALSE, FALSE, 8);
    gtk_box_pack_start(GTK_BOX(box), status, FALSE, FALSE, 4);
    gtk_widget_show_all(dialog);
    while (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT) {
        const char *query = gtk_entry_get_text(GTK_ENTRY(entry));
        GtkTextIter from, match, end;
        gtk_text_buffer_get_iter_at_mark(editor->buffer, &from,
                                         gtk_text_buffer_get_insert(editor->buffer));
        gboolean found = *query && gtk_text_iter_forward_search(&from, query,
            GTK_TEXT_SEARCH_TEXT_ONLY, &match, &end, NULL);
        if (!found && *query) {
            gtk_text_buffer_get_start_iter(editor->buffer, &from);
            found = gtk_text_iter_forward_search(&from, query, GTK_TEXT_SEARCH_TEXT_ONLY,
                                                 &match, &end, NULL);
        }
        gtk_label_set_text(GTK_LABEL(status), found ? "Match found" : "No match");
        if (found) {
            gtk_text_buffer_select_range(editor->buffer, &end, &match);
            gtk_text_view_scroll_to_iter(editor->view, &match, 0.1, FALSE, 0, 0);
        }
    }
    gtk_widget_destroy(dialog);
}

static void add_menu_item(GtkWidget *menu, GtkAccelGroup *keys, const char *label,
                          guint key, GdkModifierType modifiers, GCallback action,
                          Editor *editor, gboolean enabled)
{
    GtkWidget *item = gtk_menu_item_new_with_mnemonic(label);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), item);
    gtk_widget_set_sensitive(item, enabled);
    gtk_widget_add_accelerator(item, "activate", keys, key, modifiers, GTK_ACCEL_VISIBLE);
    g_signal_connect(item, "activate", action, editor);
}

static GtkWidget *file_menu(Editor *editor, gboolean editable)
{
    GtkAccelGroup *keys = gtk_accel_group_new();
    gtk_window_add_accel_group(editor->window, keys);
    GtkWidget *bar = gtk_menu_bar_new();
    GtkWidget *file = gtk_menu_item_new_with_mnemonic("_Document");
    GtkWidget *menu = gtk_menu_new();
    gtk_menu_shell_append(GTK_MENU_SHELL(bar), file);
    gtk_menu_item_set_submenu(GTK_MENU_ITEM(file), menu);
    add_menu_item(menu, keys, "_Save", GDK_s, GDK_CONTROL_MASK,
                  G_CALLBACK(save_current), editor, editable);
    add_menu_item(menu, keys, "Save _As…", GDK_s, GDK_CONTROL_MASK | GDK_SHIFT_MASK,
                  G_CALLBACK(save_as), editor, editable);
    add_menu_item(menu, keys, "_Find…", GDK_f, GDK_CONTROL_MASK,
                  G_CALLBACK(find), editor, TRUE);
    add_menu_item(menu, keys, "_Close", GDK_w, GDK_CONTROL_MASK,
                  G_CALLBACK(close_menu), editor, TRUE);
    g_object_unref(keys);
    return bar;
}

void bb_editor_open(GtkWindow *parent, const char *path)
{
    GError *error = NULL;
    BbOdc *doc = bb_odc_open(path, &error);
    if (!doc) {
        message(parent, "Could not open the document", error->message);
        g_error_free(error);
        return;
    }
    Editor *editor = g_new0(Editor, 1);
    editor->doc = doc;
    editor->path = g_strdup(path);
    editor->window = GTK_WINDOW(gtk_window_new(GTK_WINDOW_TOPLEVEL));
    gtk_window_set_default_size(editor->window, 760, 570);
    editors = g_list_prepend(editors, editor);
    g_signal_connect(editor->window, "delete-event", G_CALLBACK(close_window), editor);
    g_signal_connect(editor->window, "destroy", G_CALLBACK(editor_destroy), editor);

    gboolean editable = bb_odc_editable(doc);
    GtkWidget *box = gtk_vbox_new(FALSE, 0);
    gtk_container_add(GTK_CONTAINER(editor->window), box);
    gtk_box_pack_start(GTK_BOX(box), file_menu(editor, editable), FALSE, FALSE, 0);
    if (!editable || bb_odc_styled(doc)) {
        const char *text = editable
            ? "Styled document · Save changes to one text run at a time"
            : "Read-only text preview";
        GtkWidget *note = gtk_label_new(text);
        gtk_box_pack_start(GTK_BOX(box), note, FALSE, FALSE, 6);
    }
    GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll),
                                   GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_box_pack_start(GTK_BOX(box), scroll, TRUE, TRUE, 0);
    GtkWidget *view = gtk_text_view_new();
    editor->view = GTK_TEXT_VIEW(view);
    gtk_text_view_set_editable(editor->view, editable);
    gtk_text_view_set_wrap_mode(editor->view, GTK_WRAP_WORD_CHAR);
    gtk_text_view_set_left_margin(editor->view, 12);
    gtk_text_view_set_right_margin(editor->view, 12);
    gtk_container_add(GTK_CONTAINER(scroll), view);

    editor->buffer = g_object_ref(gtk_text_view_get_buffer(editor->view));
    gtk_text_buffer_set_text(editor->buffer, bb_odc_text(doc), -1);
    GtkTextIter start;
    gtk_text_buffer_get_start_iter(editor->buffer, &start);
    if (editable && bb_odc_styled(doc)) {
        GtkTextTag *embedded = gtk_text_buffer_create_tag(editor->buffer, NULL,
                                                          "editable", FALSE, NULL);
        GtkTextIter from = start, left, right;
        while (gtk_text_iter_forward_search(&from, "\xef\xbf\xbc", GTK_TEXT_SEARCH_TEXT_ONLY,
                                            &left, &right, NULL)) {
            gtk_text_buffer_apply_tag(editor->buffer, embedded, &left, &right);
            from = right;
        }
    }
    gtk_text_buffer_place_cursor(editor->buffer, &start);
    gtk_text_buffer_set_modified(editor->buffer, FALSE);
    g_signal_connect(editor->buffer, "modified-changed", G_CALLBACK(title), editor);
    title(editor->buffer, editor);
    gtk_widget_show_all(GTK_WIDGET(editor->window));
}

void bb_editor_choose(GtkWindow *parent)
{
    GtkWidget *dialog = gtk_file_chooser_dialog_new("Open BlackBox Document", parent,
        GTK_FILE_CHOOSER_ACTION_OPEN, GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL,
        GTK_STOCK_OPEN, GTK_RESPONSE_ACCEPT, NULL);
    GtkFileFilter *filter = gtk_file_filter_new();
    gtk_file_filter_set_name(filter, "BlackBox documents (*.odc)");
    gtk_file_filter_add_pattern(filter, "*.[oO][dD][cC]");
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(dialog), filter);
    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT) {
        char *path = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dialog));
        gtk_widget_destroy(dialog);
        bb_editor_open(parent, path);
        g_free(path);
    } else {
        gtk_widget_destroy(dialog);
    }
}
