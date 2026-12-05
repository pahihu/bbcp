#!/usr/bin/env python3
"""Prepare the original Linux LP64 GTK2 interfaces for the ARM64 compiler."""
from pathlib import Path
import sys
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
        # The native frontend requires the referenced pointer type first.
        declaration = "TYPE\tGdkEventFunc = PROCEDURE [ccall] (e: GdkEvent; data: SYSTEM.PTR);"
        assert source.count(declaration) == 1
        source = source.replace(declaration, "")
        anchor = "TYPE\tGdkEventKey*="
        assert source.count(anchor) == 1
        source = source.replace(anchor, declaration + "\n\n" + anchor)
        # Decorative embedded views in the interface text export.
        source = source.replace("\ufffc", "")
    # Only audited fixed-prototype calls, not the variadic GTK declarations.
    fixed = {
        "Gtk2Pango": ("font_description_new", "font_description_set_size",
                      "font_description_get_size", "font_description_free",
                      "font_description_get_family", "font_description_get_weight", "font_description_get_style",
                      "font_description_set_family", "font_description_set_style", "font_description_set_weight",
                      "font_description_set_absolute_size",
                      "context_get_language", "context_get_metrics",
                      "font_metrics_get_ascent", "font_metrics_get_descent",
                      "font_metrics_get_approximate_char_width", "font_metrics_unref",
                      "layout_new", "layout_get_context", "layout_set_text", "layout_set_font_description",
                      "layout_get_pixel_size", "layout_get_line"),
        "CairoPango": ("pango_cairo_create_layout", "pango_cairo_show_layout",
                       "pango_cairo_show_layout_line"),
        "Cairo": ("cairo_image_surface_create", "cairo_surface_status",
                  "cairo_create", "cairo_translate", "cairo_status",
                  "cairo_destroy", "cairo_surface_destroy"),
    }
    for proc in fixed.get(name, ()):
        old = f"PROCEDURE [ccall16] {proc}*"
        assert source.count(old) == 1, proc
        source = source.replace(old, f"PROCEDURE [ccall] {proc}*")
    (out / ("Lin" + name + ".cp")).write_text(source, encoding="utf-8")
