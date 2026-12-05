MODULE NativeLinGtk;
IMPORT SYSTEM, Gdk:=LinGtk2Gdk, Gtk:=LinGtk2Gtk, GObject:=LinGtk2GObject,
 Pango:=LinGtk2Pango, Cairo:=LinCairo,
 Log:=DevCompilerLog;
PROCEDURE Run*;
 VAR typ: GObject.GType; desc: Pango.PangoFontDescription;
 surface: Cairo.cairo_surface_t; context: Cairo.cairo_t;
 key: Gdk.GdkEventKeyDesc; color: Gdk.GdkColor; selection: Gtk.GtkSelectionData;
 base: SYSTEM.ADDRESS;
BEGIN
 base:=SYSTEM.ADR(key);
 ASSERT(SYSTEM.ADR(key.window)-base=8);
 ASSERT(SYSTEM.ADR(key.time)-base=20);
 ASSERT(SYSTEM.ADR(key.keyval)-base=28);
 ASSERT(SYSTEM.ADR(key.string)-base=40);
 ASSERT(SYSTEM.ADR(key.hardware_keycode)-base=48);
 base:=SYSTEM.ADR(color);
 ASSERT(SYSTEM.ADR(color.red)-base=4);
 ASSERT(SYSTEM.ADR(color.blue)-base=8);
 base:=SYSTEM.ADR(selection);
 ASSERT(SYSTEM.ADR(selection.format)-base=24);
 ASSERT(SYSTEM.ADR(selection.data)-base=32);
 ASSERT(SYSTEM.ADR(selection.length)-base=40);
 ASSERT(Gdk.gdk_keyval_to_unicode(65)=65);
 ASSERT(Gdk.gdk_unicode_to_keyval(65)=65);
 typ:=Gtk.gtk_widget_get_type();
 ASSERT(typ#0);
 ASSERT(Gtk.gtk_widget_get_type()=typ);
 desc:=Pango.font_description_new();
 ASSERT(desc#NIL);
 Pango.font_description_set_size(desc, 12288);
 ASSERT(Pango.font_description_get_size(desc)=12288);
 Pango.font_description_free(desc);
 surface:=Cairo.cairo_image_surface_create(0, 32, 16);
 ASSERT(Cairo.cairo_surface_status(surface)=0);
 context:=Cairo.cairo_create(surface);
 Cairo.cairo_translate(context, 3.25, 4.5);
 ASSERT(Cairo.cairo_status(context)=0);
 Cairo.cairo_destroy(context);
 Cairo.cairo_surface_destroy(surface);
 Log.String("Original Lin GTK2 interfaces: LP64 offsets, key conversion, GType, Pango and Cairo OK"); Log.Ln
END Run;
END NativeLinGtk.
