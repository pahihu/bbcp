#include "odc.h"

#include <gio/gio.h>
#include <string.h>

enum {
    store_nil = 0x80, store_link = 0x81, store_new = 0x82,
    store_elem = 0x83, store_newlink = 0x84,
    type_base = 0xf0, type_ext = 0xf1, type_old = 0xf2,
    max_depth = 64
};

typedef struct {
    const char *type;
    gsize start, data, end, down, next;
    gsize next_field;
} Store;

typedef struct {
    gsize length_field, raw, text_start, text_end;
    guint32 bytes;
    gboolean wide, view;
} Run;

struct BbOdc {
    GFile *source;
    gchar *data, *text, *etag;
    gsize size;
    GArray *stores, *runs;
    gsize model, run_length, metadata;
    gboolean editable;
};

static const guint8 *bytes(const BbOdc *doc)
{
    return (const guint8 *)doc->data;
}

static guint32 get32(const guint8 *p)
{
    return (guint32)p[0] | (guint32)p[1] << 8 |
           (guint32)p[2] << 16 | (guint32)p[3] << 24;
}

static void put32(guint8 *p, guint32 n)
{
    for (unsigned i = 0; i != 4; ++i) {
        p[i] = (guint8)(n >> (8 * i));
    }
}

static gboolean is_store(guint8 kind)
{
    return kind == store_new || kind == store_elem;
}

static gboolean parse_path(const guint8 *data, gsize *at, gsize limit,
                           GPtrArray *types, const char **type)
{
    while (*at < limit) {
        guint8 kind = data[(*at)++];
        const char *name = (const char *)data + *at;
        if (kind == type_old) {
            if (limit - *at < 4) {
                return FALSE;
            }
            guint32 index = get32(data + *at);
            if (index >= types->len) {
                return FALSE;
            }
            if (!*type) {
                *type = types->pdata[index];
            }
            *at += 4;
            return TRUE;
        }
        if (kind != type_base && kind != type_ext) {
            return FALSE;
        }
        const guint8 *end = memchr(data + *at, 0, limit - *at);
        if (!end || end == data + *at) {
            return FALSE;
        }
        if (!*type) {
            *type = name;
        }
        g_ptr_array_add(types, (gpointer)name);
        *at = (gsize)(end - data) + 1;
        if (kind == type_base) {
            return TRUE;
        }
    }
    return FALSE;
}

static gboolean parse_store(BbOdc *doc, GPtrArray *types, gsize *at, gsize limit,
                            unsigned depth)
{
    if (*at >= limit || depth == max_depth) {
        return FALSE;
    }
    const guint8 *data = bytes(doc);
    Store st = { .start = *at };
    guint8 kind = data[(*at)++];
    guint32 next;
    if (is_store(kind)) {
        if (!parse_path(data, at, limit, types, &st.type) || limit - *at < 16) {
            return FALSE;
        }
        st.next_field = *at + 4;
        next = get32(data + st.next_field);
        guint32 down = get32(data + *at + 8);
        guint32 size = get32(data + *at + 12);
        st.data = *at + 16;
        if (size > limit - st.data || (down && (down < 4 || down - 4 >= size))) {
            return FALSE;
        }
        st.end = st.data + size;
        if (down) {
            st.down = st.data + (down - 4);
        }
        if (next) {
            if (next >= limit - (st.next_field + 4)) {
                return FALSE;
            }
            st.next = st.next_field + 4 + next;
        }
    } else {
        gsize header;
        switch (kind) {
        case store_nil: header = 8; break;
        case store_link: case store_newlink: header = 12; break;
        default: return FALSE;
        }
        if (header > limit - *at) {
            return FALSE;
        }
        st.data = st.end = *at + header;
        st.next_field = st.end - 4;
        next = get32(data + st.next_field);
        if (next || (get32(data + st.end - 8) & 1u)) {
            if (next >= limit - st.end) {
                return FALSE;
            }
            st.next = st.end + next;
        }
    }
    if (st.next && st.next < st.end) {
        return FALSE;
    }
    g_array_append_val(doc->stores, st);
    for (gsize child = st.down; child;) {
        if (!parse_store(doc, types, &child, st.end, depth + 1)) {
            return FALSE;
        }
    }
    *at = st.next;
    return TRUE;
}

static const Store *store_at(const BbOdc *doc, gsize offset)
{
    guint first = 0, last = doc->stores->len;
    while (first < last) {
        guint mid = first + (last - first) / 2;
        const Store *st = &g_array_index(doc->stores, Store, mid);
        if (st->start == offset) {
            return st;
        }
        if (offset > st->start) {
            first = mid + 1;
        } else {
            last = mid;
        }
    }
    return NULL;
}

static const Store *child_of(const BbOdc *doc, const Store *parent, const char *type)
{
    if (!parent || !parent->down) {
        return NULL;
    }
    const Store *child = store_at(doc, parent->down);
    return child && g_strcmp0(child->type, type) == 0 ? child : NULL;
}

static gboolean take_store(const BbOdc *doc, gsize *at, gsize *child, gsize limit)
{
    if (*at != *child || !*child) {
        return FALSE;
    }
    const Store *st = store_at(doc, *child);
    if (!st || st->end > limit) {
        return FALSE;
    }
    *at = st->end;
    *child = st->next;
    return TRUE;
}

static gboolean decode_text(const BbOdc *doc, const Store *model, GArray *runs,
                            gsize raw, GString *text)
{
    const guint8 *data = bytes(doc);
    for (guint i = 0; i < runs->len; ++i) {
        Run *run = &g_array_index(runs, Run, i);
        run->raw = raw;
        run->text_start = text->len;
        if (run->bytes > model->end - raw) {
            return FALSE;
        }
        if (run->view) {
            if (data[raw] != 2) {
                return FALSE;
            }
            g_string_append_unichar(text, 0xfffc);
        } else {
            unsigned step = run->wide ? 2 : 1;
            for (gsize j = 0; j < run->bytes; j += step) {
                gunichar ch = data[raw + j];
                if (run->wide) {
                    /* TextModels.StdReader decodes the signed high byte
                     * by adding 128. This is not plain little-endian UCS-2. */
                    ch |= (gunichar)(data[raw + j + 1] ^ 0x80) << 8;
                }
                if (!ch || !g_unichar_validate(ch)) {
                    return FALSE;
                }
                g_string_append_unichar(text, ch == 13 ? '\n' : ch == 14 ? 0x2029 : ch);
            }
        }
        run->text_end = text->len;
        raw += run->bytes;
    }
    return raw == model->end;
}

static gboolean read_model(BbOdc *doc, const Store *model)
{
    gsize at = model->data, child = model->down;
    const guint8 *data = bytes(doc);
    /* Store, Elem, Models.Model, Containers.Model and TextModels.Model. */
    const unsigned versions = 4 + (data[model->start] == store_elem);
    if (model->end - at < versions + 6) {
        return FALSE;
    }
    for (unsigned i = 0; i < versions; ++i) {
        if (data[at++] != 0) {
            return FALSE;
        }
    }
    guint8 version = data[at++];
    guint32 length = get32(data + at);
    doc->metadata = at;
    at += 4;
    if (version > 1 || length > model->end - at || !length) {
        return FALSE;
    }
    gsize raw = at + length;
    GArray *runs = g_array_new(FALSE, FALSE, sizeof(Run));
    guint attrs = 0;
    gsize first_run = 0;
    gboolean one_style = TRUE;
    gboolean ok = FALSE;
    while (at < raw) {
        guint8 idx = data[at++];
        if (idx == 0xff) {
            ok = at == raw && child == 0;
            break;
        }
        if (idx > attrs || idx > 32) {
            break;
        }
        if (idx == attrs) {
            if (!take_store(doc, &at, &child, raw)) {
                break;
            }
            if (attrs < 32) {
                ++attrs;
            }
        }
        if (raw - at < 4) {
            break;
        }
        if (runs->len == 0) {
            first_run = at;
        }
        guint32 len = get32(data + at);
        Run run = { .length_field = at, .bytes = len,
                    .wide = len > G_MAXINT32, .view = len == 0 };
        at += 4;
        if (run.view) {
            if (raw - at < 8) {
                break;
            }
            at += 8;
            if (!take_store(doc, &at, &child, raw)) {
                break;
            }
            run.bytes = 1;
            one_style = FALSE;
        } else if (run.wide) {
            run.bytes = 0u - len;
            if ((run.bytes & 1u) || version == 0) {
                break;
            }
        }
        doc->editable |= !run.view;
        one_style = one_style && idx == 0;
        g_array_append_val(runs, run);
    }
    GString *text = g_string_new(NULL);
    ok = ok && decode_text(doc, model, runs, raw, text);
    if (ok) {
        doc->model = model->start;
        if (one_style) {
            doc->run_length = first_run;
        }
        doc->text = g_string_free(text, FALSE);
        doc->runs = runs;
    } else {
        g_string_free(text, TRUE);
        g_array_free(runs, TRUE);
    }
    return ok;
}

BbOdc *bb_odc_open(const char *path, GError **error)
{
    BbOdc *doc = g_new0(BbOdc, 1);
    doc->source = g_file_new_for_path(path);
    if (!g_file_load_contents(doc->source, NULL, &doc->data, &doc->size, &doc->etag, error)) {
        bb_odc_free(doc);
        return NULL;
    }
    doc->stores = g_array_new(FALSE, FALSE, sizeof(Store));
    GPtrArray *types = g_ptr_array_new();
    gsize root_offset = 8;
    gsize at = root_offset;
    gboolean ok = doc->size >= root_offset && doc->size <= G_MAXINT32 &&
         memcmp(doc->data, "CDOo\0\0\0\0", root_offset) == 0 &&
         parse_store(doc, types, &at, doc->size, 0) && at == 0;
    g_ptr_array_free(types, TRUE);
    if (ok) {
        const Store *root = store_at(doc, root_offset);
        const Store *body = child_of(doc, root, "Documents.ModelDesc");
        const Store *view = child_of(doc, body, "TextViews.StdViewDesc");
        const Store *model = child_of(doc, view, "TextModels.StdModelDesc");
        if (g_strcmp0(root->type, "Documents.StdDocumentDesc") == 0 &&
            root->end == doc->size && model && read_model(doc, model)) {
            return doc;
        }
    }
    g_set_error_literal(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
                        "Unsupported or invalid BlackBox text document");
    bb_odc_free(doc);
    return NULL;
}

void bb_odc_free(BbOdc *doc)
{
    if (doc) {
        g_object_unref(doc->source);
        g_free(doc->data);
        g_free(doc->text);
        g_free(doc->etag);
        if (doc->stores) {
            g_array_free(doc->stores, TRUE);
        }
        if (doc->runs) {
            g_array_free(doc->runs, TRUE);
        }
        g_free(doc);
    }
}

const char *bb_odc_text(const BbOdc *doc)
{
    return doc->text;
}

gboolean bb_odc_editable(const BbOdc *doc)
{
    return doc->editable;
}

gboolean bb_odc_styled(const BbOdc *doc)
{
    return doc->editable && !doc->run_length;
}

static gboolean encode_text(const char *text, GByteArray *encoded, gboolean *wide,
                            GError **error)
{
    if (!g_utf8_validate(text, -1, NULL)) {
        g_set_error_literal(error, G_FILE_ERROR, G_FILE_ERROR_INVAL, "Invalid UTF-8 text");
        return FALSE;
    }
    for (const char *p = text; *p; p = g_utf8_next_char(p)) {
        gunichar ch = g_utf8_get_char(p);
        if (ch > 0xffff || ch == 0xfffc) {
            g_set_error_literal(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
                                "This document cannot store that character");
            return FALSE;
        }
        *wide |= ch > 255 && ch != 0x2029;
    }
    for (const char *p = text; *p; p = g_utf8_next_char(p)) {
        gunichar ch = g_utf8_get_char(p);
        if (ch == '\n') {
            ch = 13;
        } else if (ch == 0x2029) {
            ch = 14;
        }
        const guint8 pair[] = { (guint8)ch, (guint8)((ch >> 8) ^ 0x80) };
        g_byte_array_append(encoded, pair, *wide ? 2 : 1);
    }
    return TRUE;
}

static GByteArray *rewrite(const BbOdc *doc, gsize start, gsize end,
                            const GByteArray *replacement, GError **error)
{
    guint64 size = (guint64)doc->size - (end - start) + replacement->len;
    if (size > G_MAXINT32) {
        g_set_error_literal(error, G_FILE_ERROR, G_FILE_ERROR_NOSPC, "Document is too large");
        return NULL;
    }
    GByteArray *out = g_byte_array_sized_new((guint)size);
    const guint8 *data = bytes(doc);
    g_byte_array_append(out, data, start);
    g_byte_array_append(out, replacement->data, replacement->len);
    g_byte_array_append(out, data + end, doc->size - end);
    gssize delta = (gssize)out->len - (gssize)doc->size;
    /* Adjust enclosing store lengths and forward links across the edit.
     * Raw text and trailing run descriptions contain no store headers. */
    for (guint i = 0; i < doc->stores->len; ++i) {
        const Store *st = &g_array_index(doc->stores, Store, i);
        if (st->start >= start) {
            break;
        }
        if (st->next >= end) {
            put32(out->data + st->next_field,
                  (guint32)((gssize)(st->next - st->next_field - 4) + delta));
        }
        if (is_store(data[st->start]) && st->data <= start && st->end >= end) {
            put32(out->data + st->data - 4, (guint32)((gssize)(st->end - st->data) + delta));
        }
    }
    return out;
}

static GByteArray *replace_plain(const BbOdc *doc, const char *utf8, GError **error)
{
    const Store *model = store_at(doc, doc->model);
    GByteArray *replacement = g_byte_array_new();
    const guint8 run[5] = { 0, 0, 0, 0, 0xff };
    g_byte_array_append(replacement, run, sizeof run);
    gboolean wide = FALSE;
    GByteArray *out = NULL;
    if (encode_text(utf8, replacement, &wide, error)) {
        guint32 length = replacement->len - sizeof run;
        put32(replacement->data, wide ? 0u - length : length);
        out = rewrite(doc, doc->run_length, model->end, replacement, error);
        if (out) {
            out->data[doc->metadata - 1] = wide ? 1 : 0;
            put32(out->data + doc->metadata,
                  (guint32)(doc->run_length + sizeof run - doc->metadata - 4));
        }
    }
    g_byte_array_free(replacement, TRUE);
    return out;
}

static const Run *changed_run(const BbOdc *doc, const char *utf8,
                              gsize *old_end, gsize *new_end)
{
    const char *old = doc->text;
    *old_end = strlen(old);
    *new_end = strlen(utf8);
    gsize from = 0;
    while (old[from] && old[from] == utf8[from]) {
        ++from;
    }
    while (from && ((guint8)old[from] & 0xc0u) == 0x80u) {
        --from;
    }
    while (*old_end > from && *new_end > from && old[*old_end - 1] == utf8[*new_end - 1]) {
        --*old_end;
        --*new_end;
    }
    while (((guint8)old[*old_end] & 0xc0u) == 0x80u) {
        ++*old_end;
        ++*new_end;
    }
    for (guint i = 0; i < doc->runs->len; ++i) {
        const Run *run = &g_array_index(doc->runs, Run, i);
        if (!run->view && from >= run->text_start && *old_end <= run->text_end) {
            return run;
        }
    }
    return NULL;
}

static GByteArray *replace_styled(const BbOdc *doc, const char *utf8, GError **error)
{
    gsize old_end, new_end;
    const Run *run = changed_run(doc, utf8, &old_end, &new_end);
    if (!run) {
        g_set_error_literal(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
                            "Save changes to one formatted text run at a time");
        return NULL;
    }
    gsize after = run->text_end - old_end;
    gsize length = new_end + after - run->text_start;
    if (!length) {
        g_set_error_literal(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
                            "A formatted text run must keep at least one character");
        return NULL;
    }
    char *text = g_strndup(utf8 + run->text_start, length);
    GByteArray *replacement = g_byte_array_new();
    gboolean wide = FALSE;
    GByteArray *out = NULL;
    if (encode_text(text, replacement, &wide, error)) {
        out = rewrite(doc, run->raw, run->raw + run->bytes, replacement, error);
        if (out) {
            put32(out->data + run->length_field, wide ? 0u - replacement->len : replacement->len);
            if (wide) {
                out->data[doc->metadata - 1] = 1;
            }
        }
    }
    g_byte_array_free(replacement, TRUE);
    g_free(text);
    return out;
}

static gboolean write_document(const BbOdc *doc, const char *path, const char *data,
                               gsize size, GError **error)
{
    GFile *destination = g_file_new_for_path(path);
    const char *etag = g_file_equal(destination, doc->source) ? doc->etag : NULL;
    gboolean ok = g_file_replace_contents(destination, data, size, etag, FALSE,
                                          G_FILE_CREATE_NONE, NULL, NULL, error);
    g_object_unref(destination);
    return ok;
}

gboolean bb_odc_save(const BbOdc *doc, const char *path, const char *utf8, GError **error)
{
    if (strcmp(doc->text, utf8) == 0) {
        return write_document(doc, path, doc->data, doc->size, error);
    }
    if (!bb_odc_editable(doc) || !*utf8 || !g_utf8_validate(utf8, -1, NULL)) {
        g_set_error_literal(error, G_FILE_ERROR, G_FILE_ERROR_INVAL,
                            "Saving requires nonempty UTF-8 text");
        return FALSE;
    }
    GByteArray *out = bb_odc_styled(doc) ? replace_styled(doc, utf8, error)
                                        : replace_plain(doc, utf8, error);
    if (!out) {
        return FALSE;
    }
    gboolean ok = write_document(doc, path, (const gchar *)out->data, out->len, error);
    g_byte_array_free(out, TRUE);
    return ok;
}
