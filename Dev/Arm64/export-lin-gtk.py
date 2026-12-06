#!/usr/bin/env python3
"""Prepare the original Linux LP64 GTK2 interfaces for the ARM64 compiler."""
from pathlib import Path
import sys
import re
from runpy import run_path
read = run_path(str(Path(__file__).with_name("export-foundation.py")))["read"]

repo = Path(__file__).resolve().parents[2]
out = Path(sys.argv[1])
out.mkdir(parents=True, exist_ok=True)
interfaces = (
    ("Gtk2GLib", "Mod", "libglib-2.0.so.0", "glib2"),
    ("Gtk2GObject", "Mod64", "libgobject-2.0.so.0", "gobject2"),
    ("Gtk2Pango", "Mod", "libpango-1.0.so.0", "pango"),
    ("Gtk2Gdk", "Mod64", "libgdk-x11-2.0.so.0", "gdk2"),
    ("Gtk2Gtk", "Mod64", "libgtk-x11-2.0.so.0", "gtk2"),
    ("Cairo", "Mod", "libcairo.so.2", "cairo"),
    ("CairoPango", "Mod", "libpangocairo-1.0.so.0", "pangocairo"),
)
for name, variant, soname, alias in interfaces:
    source = read(repo / "Lin" / variant / (name + ".odc"))
    old = f'MODULE Lin{name} ["{soname}"];'
    assert source.startswith(old), name
    source = source.replace(old, f'MODULE Lin{name} ["{alias}"];', 1)
    if name == "Gtk2Gdk":
        # Focus events are C records too, not managed CP heap objects.
        assert source.count("GdkEventFocus* = POINTER TO RECORD") == 1
        source = source.replace("GdkEventFocus* = POINTER TO RECORD", "GdkEventFocus* = POINTER TO RECORD [untagged]")
        # Make the pointer convention explicit also for inline and
        # forward-declared event records in imported symbol files.
        for event in ("GdkEvent", "GdkEventKey", "GdkEventButton", "GdkEventConfigure",
                      "GdkEventExpose", "GdkEventFocus", "GdkEventMotion", "GdkEventScroll"):
            pattern = rf"({event}\*\s*=\s*POINTER)\s+TO"
            source, count = re.subn(pattern, r"\1 [untagged] TO", source)
            assert count == 1, event
        # The native frontend requires the referenced pointer type first.
        declaration = "TYPE\tGdkEventFunc = PROCEDURE [ccall] (e: GdkEvent; data: SYSTEM.PTR);"
        assert source.count(declaration) == 1
        source = source.replace(declaration, "")
        anchor = "TYPE\tGdkEventKey*="
        assert source.count(anchor) == 1
        source = source.replace(anchor, declaration + "\n\n" + anchor)
        assert source.count("TYPE\tGdkRegion =") == 1
        source = source.replace("TYPE\tGdkRegion =", "TYPE\tGdkRegion* =")
        assert source.count("TYPE\tGdkImage =") == 1
        source = source.replace("TYPE\tGdkImage =", "TYPE\tGdkImage* =")
        # Readback functions used by the real-display LinPorts witness.
        for proc in ("gdk_drawable_get_image", "gdk_image_get_pixel", "gdk_image_unref"):
            old = f"PROCEDURE [ccall] {proc}("
            assert source.count(old) == 1, proc
            source = source.replace(old, f"PROCEDURE [ccall] {proc}*(")
        assert source.count("PROCEDURE [ccall] gdk_flush;") == 1
        source = source.replace("PROCEDURE [ccall] gdk_flush;", "PROCEDURE [ccall] gdk_flush*;")
        assert source.count("gdk_cairo_create* (window: GdkWindow)") == 1
        source = source.replace("gdk_cairo_create* (window: GdkWindow)", "gdk_cairo_create* (drawable: GdkDrawable)")
        # Pixel readback through GdkPixbuf, rather than backend-specific GdkImage.
        old = "gdk_pixbuf_get_from_drawable(dest:GdkPixbuf ; src: GdkBitmap;"
        assert source.count(old) == 1
        source = source.replace(old, "gdk_pixbuf_get_from_drawable*(dest:GdkPixbuf ; src: GdkDrawable;")
        for proc in ("gdk_gc_set_rgb_fg_color", "gdk_drawable_get_colormap"):
            old = f"PROCEDURE [ccall] {proc}("
            assert source.count(old) == 1
            source = source.replace(old, f"PROCEDURE [ccall] {proc}*(")
        # GDK links GdkPixbuf; the foreign resolver searches its dependencies.
        end = "END LinGtk2Gdk."
        assert source.count(end) == 1
        anchor = "TYPE\tGdkPixbuf*="
        assert source.count(anchor) == 1
        source = source.replace(anchor, "TYPE RGBBytes* = POINTER TO ARRAY [untagged] OF SHORTCHAR;\n" + anchor)
        source = source.replace(end, """
PROCEDURE [ccall] gdk_pixbuf_new* (colorspace, hasAlpha, bitsPerSample, width, height: INTEGER): GdkPixbuf;
PROCEDURE [ccall] gdk_pixbuf_fill* (pixbuf: GdkPixbuf; rgba: INTEGER);
PROCEDURE [ccall] gdk_pixbuf_get_pixels* (pixbuf: GdkPixbuf): RGBBytes;
PROCEDURE [ccall] gdk_pixbuf_get_n_channels* (pixbuf: GdkPixbuf): INTEGER;
END LinGtk2Gdk.""")
        # Pure region geometry functions are useful for displayless ABI tests.
        for proc in ("gdk_region_rectangle", "gdk_region_get_clipbox", "gdk_region_destroy", "gdk_region_polygon"):
            old = f"PROCEDURE [ccall] {proc}("
            assert source.count(old) == 1, proc
            source = source.replace(old, f"PROCEDURE [ccall] {proc}*(")
        # Decorative embedded views in the interface text export.
        source = source.replace("\ufffc", "")
    if name == "Gtk2GObject":
        end = "END LinGtk2GObject."
        assert source.count(end) == 1
        source = source.replace(end, "PROCEDURE [ccall] g_object_ref_sink* (object: GObject): GObject;\n" + end)
    if name == "Gtk2Gtk":
        # The original LP64 declaration padded before data but not display.
        # Explicitly align the final pointer after C int length.
        old = "length*: INTEGER;\n\t\t\tdisplay: Gdk.GdkDisplay;"
        assert source.count(old) == 1
        source = source.replace(old, "length*: INTEGER;\n\t\t\tsdpad1: INTEGER;\n\t\t\tdisplay*: Gdk.GdkDisplay;")
        # Gtk selection APIs use gboolean (C int), not CP BOOLEAN.
        old = "gtk_selection_convert* (widget: GtkWidget; selection, target: Gdk.GdkAtom; time: INTEGER): BOOLEAN;"
        assert source.count(old) == 1
        source = source.replace(old, old.replace("BOOLEAN", "INTEGER"))
        # GTK2 returns gulong, not a 32-bit handler ID.
        old = "destroy_func:GtkDestroyNotify; object_signal: INTEGER; after:INTEGER): INTEGER;"
        assert source.count(old) == 1
        source = source.replace(old, "destroy_func:GtkDestroyNotify; object_signal: INTEGER; after:INTEGER): SYSTEM.ADDRESS;")
        # GdkColor's legacy floating-point API takes a raw gdouble*,
        # not a Component Pascal fixed-array VAR descriptor.
        old = "colorsel: GtkColorSelection; VAR color: GtkColors);"
        assert source.count(old) == 2
        source = source.replace(old, "colorsel: GtkColorSelection; color: SYSTEM.ADDRESS);")
        # Message formatting is variadic too. Use NIL format and an escaped
        # literal markup string through the fixed-prototype setter instead.
        old = "type: GtkMessageType; buttons: GtkButtonsType; IN message_format: String; str: PString): GtkMessageDialog;"
        assert source.count(old) == 1
        source = source.replace(old, """type: GtkMessageType; buttons: GtkButtonsType; message_format: PString): GtkMessageDialog;
        PROCEDURE [ccall] gtk_message_dialog_set_markup* (dialog: GtkMessageDialog; str: PString);
        PROCEDURE [ccall] gtk_message_dialog_get_type* (): SYSTEM.ADDRESS;
        PROCEDURE [ccall] gtk_message_dialog_get_message_area* (dialog: GtkMessageDialog): GtkWidget;
        PROCEDURE [ccall] gtk_container_get_children* (container: GtkContainer): GLib.GList;
        PROCEDURE [ccall] gtk_label_get_type* (): SYSTEM.ADDRESS;
        PROCEDURE [ccall] gtk_label_get_text* (label: GtkLabel): PString;
        PROCEDURE [ccall] gtk_dialog_get_widget_for_response* (dialog: GtkDialog; response: INTEGER): GtkWidget;
        PROCEDURE [ccall] gtk_color_selection_dialog_get_color_selection* (dialog: GtkColorSelectionDialog): GtkColorSelection;
        PROCEDURE [ccall] gtk_color_selection_dialog_get_type* (): SYSTEM.ADDRESS;
        PROCEDURE [ccall] gtk_font_selection_dialog_get_type* (): SYSTEM.ADDRESS;""")
        # AAPCS64 Darwin puts variadic arguments on the stack. Pass a NIL
        # first button (no variadic arguments), then add buttons via fixed calls.
        start = source.index("PROCEDURE [ccall] gtk_file_chooser_dialog_new*")
        end = source.index("): GtkFileChooserDialog;", start) + len("): GtkFileChooserDialog;")
        source = source[:start] + """PROCEDURE [ccall] gtk_file_chooser_dialog_new* (title: PString;
            parent: GtkWindow; action: INTEGER; first_button: PString): GtkFileChooserDialog;
        PROCEDURE [ccall] gtk_dialog_add_button* (dialog: GtkDialog; text: PString; response: INTEGER): GtkWidget;
        PROCEDURE [ccall] gtk_dialog_response* (dialog: GtkDialog; response: INTEGER);
        PROCEDURE [ccall] gtk_window_list_toplevels* (): GLib.GList;
        PROCEDURE [ccall] gtk_file_chooser_get_type* (): SYSTEM.ADDRESS;
        PROCEDURE [ccall] gtk_widget_get_visible* (widget: GtkWidget): INTEGER;
        PROCEDURE [ccall] gtk_file_chooser_set_current_folder* (fc: GtkDialog; folder: PString): INTEGER;
        """ + source[end:]
        old = "gtk_file_chooser_set_filename* (fc: GtkDialog; IN filename: String);"
        assert source.count(old) == 1
        source = source.replace(old, "gtk_file_chooser_set_filename* (fc: GtkDialog; filename: PString): INTEGER;")
    if name == "Gtk2GLib":
        old = "PROCEDURE [ccall16] g_usleep (microseconds: INTEGER );"
        assert source.count(old)==1
        source=source.replace(old,"PROCEDURE [ccall] g_usleep* (microseconds: gulong);")
        for flag in ("G_SPAWN_DO_NOT_REAP_CHILD", "G_SPAWN_SEARCH_PATH"):
            source = source.replace(flag + " =", flag + "* =")
        # Unix GPid and status are C int; argv is a raw NULL-terminated
        # pointer vector, not a tagged CP open array.
        start = source.index("PROCEDURE [ccall16] g_spawn_async (")
        end = source.index(": gboolean;", start) + len(": gboolean;")
        source = source[:start] + """PROCEDURE [ccall] g_spawn_async* (working_directory, argv, envp: SYSTEM.ADDRESS;
            flags: INTEGER; child_setup, user_data: SYSTEM.ADDRESS;
            OUT child_pid: INTEGER; OUT [nil] error: GError): gboolean;""" + source[end:]
        for old,new in (
            ("PROCEDURE [ccall16] g_spawn_close_pid (pid: GPid );",
             "PROCEDURE [ccall] g_spawn_close_pid* (pid: INTEGER);"),
            ("PROCEDURE [ccall16] g_child_watch_add ( pid: GPid; function: GChildWatchFunc; data: gpointer ): guint;",
             "PROCEDURE [ccall] g_child_watch_add* (pid: INTEGER; function: SYSTEM.ADDRESS; data: gpointer): guint;"),
        ):
            assert source.count(old)==1, old
            source=source.replace(old,new)
        old = "PROCEDURE [ccall16] g_markup_escape_text (text: PString; length: INTEGER ): PString;"
        assert source.count(old) == 1
        source = source.replace(old, "PROCEDURE [ccall] g_markup_escape_text* (text: PString; length: gssize): PString;")
        old = "PROCEDURE [ccall16] g_filename_from_utf8 (utf8string: PString; len: INTEGER; OUT bytes_read, bytes_written: INTEGER; OUT error: GError ): PString;"
        assert source.count(old) == 1
        source = source.replace(old, "PROCEDURE [ccall] g_filename_from_utf8* (utf8string: PString; len: gssize; OUT [nil] bytes_read, bytes_written: gsize; OUT [nil] error: GError ): PString;")
        # Fixed-prototype event loop calls. GSourceFunc is a C callback.
        for proc in ("g_main_context_iteration", "g_source_remove"):
            old = f"PROCEDURE [ccall16] {proc} ("
            assert source.count(old) == 1
            source = source.replace(old, f"PROCEDURE [ccall] {proc}* (")
        old = "PROCEDURE [ccall16] g_timeout_add* ( interval: guint; function: GSourceFunc; data: gpointer"
        assert source.count(old) == 1
        # The backend accepts raw callback addresses for C calls.
        source = source.replace(old, "PROCEDURE [ccall] g_timeout_add* ( interval: guint; function: SYSTEM.ADDRESS; data: gpointer")
        # Fixed-prototype callback-taking sort; C size_t is LP64.
        old = """PROCEDURE [ccall16] g_qsort_with_data (pbase: gpointer; total_elems: INTEGER;
                               size: INTEGER;
                               compare_func: GCompareDataFunc;
                               user_data: gpointer );"""
        assert source.count(old) == 1
        source = source.replace(old, """PROCEDURE [ccall] g_qsort_with_data* (pbase: gpointer; total_elems: INTEGER;
                               size: gsize;
                               compare_func: SYSTEM.ADDRESS;
                               user_data: gpointer );""")
        # These original 32-bit declarations use INTEGER for C long/size_t.
        # Quartz and AMD64/AArch64 Linux are LP64; output counters are 8 bytes.
        replacements = {
            "g_utf16_to_utf8": ("len: INTEGER; OUT [nil] items_read,items_written: INTEGER;",
                               "len: glong; OUT [nil] items_read,items_written: glong;"),
            "g_locale_to_utf8": ("len: INTEGER; OUT [nil] bytes_read, bytes_written: INTEGER;",
                                 "len: gssize; OUT [nil] bytes_read, bytes_written: gsize;"),
        }
        for proc, (old, new) in replacements.items():
            lines = source.splitlines(keepends=True)
            matches = [i for i, line in enumerate(lines)
                       if f"PROCEDURE [ccall16] {proc}*" in line]
            assert len(matches) == 1 and lines[matches[0]].count(old) == 1, proc
            lines[matches[0]] = lines[matches[0]].replace(old, new)
            source = "".join(lines)
    # Only audited fixed-prototype calls, not the variadic GTK declarations.
    fixed = {
        "Gtk2GLib": ("g_utf16_to_utf8", "g_locale_to_utf8", "g_free",
                      "g_filename_from_uri", "g_filename_to_utf8", "g_ascii_strcasecmp",
                      "g_file_test", "g_mkstemp", "g_rename", "g_unlink", "g_error_free", "g_strfreev", "g_list_free"),
        "Gtk2Pango": ("font_description_new", "font_description_set_size",
                      "font_description_get_size", "font_description_free",
                      "font_description_get_family", "font_description_get_weight", "font_description_get_style",
                      "font_description_set_family", "font_description_set_style", "font_description_set_weight",
                      "font_description_set_absolute_size",
                      "context_get_language", "context_get_metrics",
                      "font_metrics_get_ascent", "font_metrics_get_descent",
                      "font_metrics_get_approximate_char_width", "font_metrics_unref",
                      "layout_new", "layout_get_context", "layout_set_text", "layout_set_font_description",
                      "layout_get_pixel_size", "layout_get_line", "layout_line_get_pixel_extents",
                      "font_description_from_string", "attr_list_new", "attr_list_insert",
                      "attr_list_unref", "attr_underline_new", "pango_attr_strikethrough_new",
                      "layout_set_attributes", "layout_line_index_to_x", "layout_line_x_to_index"),
        "CairoPango": ("pango_cairo_create_layout", "pango_cairo_show_layout",
                       "pango_cairo_show_layout_line"),
        "Cairo": ("cairo_pdf_surface_create", "cairo_pdf_surface_set_size", "cairo_surface_finish", "cairo_show_page", "cairo_image_surface_create", "cairo_surface_status",
                  "cairo_create", "cairo_translate", "cairo_status",
                  "cairo_destroy", "cairo_surface_destroy", "cairo_save", "cairo_restore",
                  "cairo_scale", "cairo_rectangle", "cairo_arc", "cairo_clip",
                  "cairo_set_source_rgb", "cairo_move_to", "cairo_line_to",
                  "cairo_paint", "cairo_curve_to", "cairo_close_path", "cairo_new_path", "cairo_set_line_width",
                  "cairo_set_line_cap", "cairo_set_line_join", "cairo_stroke", "cairo_fill"),
    }
    for proc in fixed.get(name, ()):
        old = f"PROCEDURE [ccall16] {proc}*"
        assert source.count(old) == 1, proc
        source = source.replace(old, f"PROCEDURE [ccall] {proc}*")
    if name == "Cairo":
        source = source.replace("END LinCairo.", """PROCEDURE [ccall] cairo_surface_flush* (s: cairo_surface_t);
PROCEDURE [ccall] cairo_image_surface_get_data* (s: cairo_surface_t): SYSTEM.ADDRESS;
PROCEDURE [ccall] cairo_image_surface_get_stride* (s: cairo_surface_t): INTEGER;
END LinCairo.""")
    (out / ("Lin" + name + ".cp")).write_text(source, encoding="utf-8")
