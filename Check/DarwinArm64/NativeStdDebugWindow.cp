MODULE NativeStdDebugWindow;
IMPORT LinGuiStart, StdInterpreter, LinFonts, LinBackends, StdWindows, StdDocuments, StdCmds,
 Services, Windows, Views, TextViews, StdDebug, Gtk := LinGtk2Gtk, Gdk := LinGtk2Gdk, NativeStdDebugProbe,
 Log := DevCompilerLog;

VAR values: BOOLEAN;

PROCEDURE Open(): Windows.Window;
 VAR w: Windows.Window; v: Views.View;
BEGIN
 StdWindows.Init; StdDocuments.Install;
 StdWindows.guardedCloseHook := StdCmds.CloseThis;
 ASSERT(Windows.dir.First() = NIL);
 NativeStdDebugProbe.Trigger;
 ASSERT(Windows.dir.First() = NIL);
 Services.actionHook.Step;
 w := Windows.dir.First(); ASSERT(w # NIL);
 v := w.doc.ThisView(); ASSERT(v IS TextViews.View);
 NativeStdDebugProbe.CheckText(v(TextViews.View).ThisModel(), values);
 RETURN w
END Open;

PROCEDURE Run*;
 VAR res: INTEGER; w: Windows.Window;
BEGIN
 w := Open(); ASSERT(w # NIL);
 Log.String("StdDebug: trap window opened. Inspect its three frames, then close it."); Log.Ln;
 WHILE Windows.dir.First() # NIL DO res := Gtk.gtk_main_iteration() END;
 Log.String("StdDebug: trap window closed"); Log.Ln
END Run;

PROCEDURE Check*;
 VAR w: Windows.Window; res, count, width, height: INTEGER; backend: LinBackends.Backend;
BEGIN
 w := Open(); count := 0;
 WHILE Gtk.gtk_events_pending() & (count < 100) DO
  res := Gtk.gtk_main_iteration(); INC(count)
 END;
 backend := w(StdWindows.Window).backend(LinBackends.Backend);
 Gtk.gtk_window_get_size(backend.wnd, width, height);
 ASSERT((width > 0) & (width <= Gdk.gdk_screen_width()));
 ASSERT((height > 0) & (height <= Gdk.gdk_screen_height()));
 Windows.dir.Close(w); ASSERT(Windows.dir.First() = NIL);
 Log.String("StdDebug: GTK trap window, captured frame text and close OK"); Log.Ln
END Check;

PROCEDURE RunValues*;
BEGIN values := TRUE; Run END RunValues;

PROCEDURE CheckValues*;
BEGIN values := TRUE; Check END CheckValues;

END NativeStdDebugWindow.
