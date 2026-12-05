MODULE NativeLinSignalWindow;
IMPORT SYSTEM, Kernel, Gtk:=LinGtk2Gtk, Gdk:=LinGtk2Gdk, U:=LinGtk2Util,
 LinPorts, LinFonts, Ports, Log:=DevCompilerLog;
VAR expected: Gtk.GtkDrawingArea; port: LinPorts.Port; rider: LinPorts.Rider;
 count: INTEGER;
PROCEDURE [ccall] Expose(widget: Gtk.GtkWidget; event: Gdk.GdkEventExpose; data: SYSTEM.ADDRESS): INTEGER;
BEGIN
 ASSERT(widget=expected); ASSERT(event#NIL); ASSERT(event.window=expected.window);
 ASSERT(data=123456789ABCDEF0L);
 ASSERT((event.area.width>0)&(event.area.height>0));
 rider.SetRect(event.area.x,event.area.y,event.area.x+event.area.width,event.area.y+event.area.height);
 rider.DrawRect(0,0,160,120,Ports.fill,Ports.white);
 rider.DrawRect(10,10,40,40,Ports.fill,Ports.black);
 INC(count); Kernel.Collect;
 RETURN 1
END Expose;
PROCEDURE Run*;
 VAR win: Gtk.GtkWindow; handler: SYSTEM.ADDRESS; i,j: INTEGER;
BEGIN
 win:=Gtk.gtk_window_new(Gtk.GTK_WINDOW_TOPLEVEL); ASSERT(win#NIL);
 expected:=Gtk.gtk_drawing_area_new(); ASSERT(expected#NIL);
 Gtk.gtk_window_set_default_size(win,160,120);
 Gtk.gtk_container_add(win,expected);
 NEW(port); port.Init(LinFonts.pixel,FALSE); port.SetDA(expected); port.SetSize(160,120);
 rider:=port.NewRider(); count:=0;
 handler:=U.gtk_signal_connect(expected,"expose-event",SYSTEM.ADR(Expose),123456789ABCDEF0L);
 ASSERT(handler#0);
 Gtk.gtk_widget_show_all(win); Gtk.gtk_widget_show_now(win);
 Gtk.gtk_widget_queue_draw_area(expected,0,0,160,120);
 i:=0;
 WHILE Gtk.gtk_events_pending() & (i<100) DO j:=Gtk.gtk_main_iteration(); INC(i) END;
 ASSERT(count>0);
 U.gtk_signal_disconnect_by_func(expected,SYSTEM.ADR(Expose),123456789ABCDEF0L);
 Gtk.gtk_widget_destroy(win);
 expected:=NIL; rider:=NIL; port:=NIL;
 Log.String("Original LinGtk2Util: typed GTK expose callback and LinPorts drawing OK"); Log.Ln
END Run;
END NativeLinSignalWindow.
