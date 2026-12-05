MODULE NativeLinSignals;
IMPORT SYSTEM, Kernel, Gtk:=LinGtk2Gtk, U:=LinGtk2Util, GLib:=LinGtk2GLib, GObject:=LinGtk2GObject,
 Log:=DevCompilerLog;
TYPE Cell = RECORD [untagged] value: INTEGER END;
     Node = POINTER TO RECORD value: INTEGER END;
VAR expected: Gtk.GtkAdjustment; calls,afterCalls: INTEGER;
PROCEDURE [ccall] Changed(a: Gtk.GtkAdjustment; data: SYSTEM.ADDRESS);
BEGIN
 ASSERT(a=expected); ASSERT(data=123456789ABCDEF0L);
 INC(calls); Kernel.Collect
END Changed;
PROCEDURE [ccall] AfterChanged(a: Gtk.GtkAdjustment; data: SYSTEM.ADDRESS);
BEGIN
 ASSERT(a=expected); ASSERT(data=42); INC(afterCalls)
END AfterChanged;
PROCEDURE [ccall] Compare(VAR a,b: Cell; data: SYSTEM.ADDRESS): INTEGER;
BEGIN
 ASSERT(data=123456789ABCDEF0L);
 IF a.value<b.value THEN RETURN -1 ELSIF a.value>b.value THEN RETURN 1 ELSE RETURN 0 END
END Compare;
PROCEDURE Run*;
 VAR id,after: SYSTEM.ADDRESS; cells: ARRAY 4 OF Cell; root: GObject.GObject; node: Node; uri,host,utf: GLib.PString; err: GLib.GError;
BEGIN
 host:=NIL; err:=NIL;
 uri:=GLib.g_filename_from_uri("file:///tmp/a%20b",host,err);
 ASSERT((uri#NIL)&(err=NIL)&(host=NIL)); ASSERT(uri$="/tmp/a b");
 utf:=GLib.g_filename_to_utf8(uri,-1,NIL,NIL,err);
 ASSERT((utf#NIL)&(err=NIL)); ASSERT(utf$="/tmp/a b");
 GLib.g_free(SYSTEM.VAL(GLib.gpointer,utf)); GLib.g_free(SYSTEM.VAL(GLib.gpointer,uri));
 uri:=GLib.g_filename_from_uri("https://example.invalid/a",host,err);
 ASSERT((uri=NIL)&(err#NIL)); GLib.g_error_free(err);
 cells[0].value:=7; cells[1].value:=-1; cells[2].value:=5; cells[3].value:=0;
 GLib.g_qsort_with_data(SYSTEM.ADR(cells),4,SIZE(Cell),SYSTEM.ADR(Compare),123456789ABCDEF0L);
 ASSERT((cells[0].value=-1)&(cells[1].value=0)&(cells[2].value=5)&(cells[3].value=7));
 expected:=Gtk.gtk_adjustment_new(0,0,100,1,10,10); ASSERT(expected#NIL);
 root:=GObject.g_object_ref_sink(expected); ASSERT(root=expected);
 NEW(node); node.value:=12345;
 calls:=0; afterCalls:=0;
 id:=U.gtk_signal_connect(expected,"changed",SYSTEM.ADR(Changed),123456789ABCDEF0L);
 after:=U.gtk_signal_connect_after(expected,"changed",SYSTEM.ADR(AfterChanged),42);
 ASSERT((id#0)&(after#0)&(id#after));
 Gtk.gtk_adjustment_changed(expected);
 ASSERT((calls=1)&(afterCalls=1));
 U.gtk_signal_handler_block_by_func(expected,SYSTEM.ADR(Changed),123456789ABCDEF0L);
 Gtk.gtk_adjustment_changed(expected);
 ASSERT((calls=1)&(afterCalls=2));
 U.gtk_signal_handler_unblock_by_func(expected,SYSTEM.ADR(Changed),123456789ABCDEF0L);
 Gtk.gtk_adjustment_changed(expected);
 ASSERT((calls=2)&(afterCalls=3));
 ASSERT(node.value=12345);
 U.gtk_signal_disconnect_by_func(expected,SYSTEM.ADR(Changed),123456789ABCDEF0L);
 U.gtk_signal_disconnect_by_func(expected,SYSTEM.ADR(AfterChanged),42);
 Gtk.gtk_adjustment_changed(expected); ASSERT((calls=2)&(afterCalls=3));
 GObject.g_object_unref(root); expected:=NIL;
 Log.String("Original LinGtk2Util: typed signal callbacks, 64-bit data and handler IDs, block/unblock/disconnect and GC OK"); Log.Ln
END Run;
END NativeLinSignals.
