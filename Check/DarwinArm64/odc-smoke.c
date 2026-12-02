#include "odc.h"

#include <gio/gio.h>
#include <stdio.h>
#include <string.h>

static int ok_error(GError *error)
{
    if (error) {
        fprintf(stderr, "%s\n", error->message);
        g_error_free(error);
        return 0;
    }
    return 1;
}

int main(int argc, char **argv)
{
    if (argc != 6) {
        return 1;
    }
    const char *edited = "Kő és tűz\nEdited document.\n";
    GError *error = NULL;
    BbOdc *doc = bb_odc_open(argv[1], &error);
    if (!doc) {
        ok_error(error);
        return 1;
    }
    int ok = bb_odc_editable(doc) &&
             strcmp(bb_odc_text(doc), "Plain document\nŐrség\n") == 0 &&
             bb_odc_save(doc, argv[2], edited, &error);
    bb_odc_free(doc);
    if (!ok_error(error) || !ok) {
        return 1;
    }
    error = NULL;
    doc = bb_odc_open(argv[2], &error);
    ok = doc && bb_odc_editable(doc) && strcmp(bb_odc_text(doc), edited) == 0;
    if (ok) {
        GFile *file = g_file_new_for_path(argv[2]);
        ok = g_file_set_attribute_uint64(file, G_FILE_ATTRIBUTE_TIME_MODIFIED, 1,
                                         G_FILE_QUERY_INFO_NONE, NULL, &error);
        g_object_unref(file);
    }
    if (!ok_error(error) || !ok) {
        bb_odc_free(doc);
        return 1;
    }
    error = NULL;
    ok = !bb_odc_save(doc, argv[2], "Stale edit", &error) &&
         g_error_matches(error, G_IO_ERROR, G_IO_ERROR_WRONG_ETAG);
    bb_odc_free(doc);
    g_clear_error(&error);
    if (!ok) {
        fputs("Stale save was not rejected\n", stderr);
        return 1;
    }
    doc = bb_odc_open(argv[3], &error);
    const char *text = doc ? bb_odc_text(doc) : NULL;
    const char *module = text ? strstr(text, "MODULE TextModels;") : NULL;
    if (!ok_error(error) || !module || !bb_odc_styled(doc) ||
        !strstr(text, "\xef\xbf\xbc")) {
        bb_odc_free(doc);
        return 1;
    }
    const char *insert = module + strlen("MODULE TextModels");
    GString *changed = g_string_new_len(text, insert - text);
    g_string_append(changed, "Edited");
    g_string_append(changed, insert);
    error = NULL;
    ok = bb_odc_save(doc, argv[4], changed->str, &error);
    if (!ok_error(error) || !ok) {
        g_string_free(changed, TRUE);
        bb_odc_free(doc);
        return 1;
    }
    error = NULL;
    ok = !bb_odc_save(doc, argv[4], "Replace all rich text", &error) && error;
    g_clear_error(&error);
    bb_odc_free(doc);
    doc = bb_odc_open(argv[4], &error);
    ok = ok && doc && bb_odc_styled(doc) && strcmp(bb_odc_text(doc), changed->str) == 0;
    g_string_free(changed, TRUE);
    bb_odc_free(doc);
    if (!ok_error(error) || !ok) {
        return 1;
    }

    error = NULL;
    doc = bb_odc_open(argv[5], &error);
    ok = !doc && error;
    bb_odc_free(doc);
    g_clear_error(&error);
    return ok ? 0 : 1;
}
