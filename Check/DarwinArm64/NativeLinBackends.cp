MODULE NativeLinBackends;
IMPORT Kernel, Windows, StdWindows, Documents, Views, Ports, LinBackends,
 Gtk:=LinGtk2Gtk, Log:=DevCompilerLog;
TYPE TestView = POINTER TO RECORD (Views.View) END;
VAR restores: INTEGER;
PROCEDURE (v: TestView) Restore(f: Views.Frame; l,t,r,b: INTEGER);
BEGIN
 INC(restores);
 f.DrawRect(l,t,r,b,Ports.fill,Ports.white);
 f.DrawRect(10*Ports.point,10*Ports.point,40*Ports.point,40*Ports.point,Ports.fill,Ports.black)
END Restore;
PROCEDURE Pump;
 VAR i,j: INTEGER;
BEGIN i:=0; WHILE Gtk.gtk_events_pending() & (i<100) DO j:=Gtk.gtk_main_iteration(); INC(i) END
END Pump;
PROCEDURE Run*;
 VAR v: TestView; doc: Documents.Document; w: Windows.Window;
 backend: LinBackends.Backend; width,height: INTEGER;
BEGIN
 ASSERT(StdWindows.backendDir#NIL); ASSERT(Windows.dir#NIL);
 StdWindows.backendDir.GetBounds(width,height); ASSERT((width>0)&(height>0));
 Log.String("LinBackends directory installed"); Log.Ln;
 NEW(v); doc:=Documents.dir.New(v,160*Ports.point,120*Ports.point);
 w:=Windows.dir.New(); ASSERT(w#NIL); ASSERT(w IS StdWindows.Window);
 ASSERT(w(StdWindows.Window).backend IS LinBackends.Backend);
 backend:=w(StdWindows.Window).backend(LinBackends.Backend);
 ASSERT(backend.wnd#NIL); ASSERT(w.port#NIL);
 Log.String("LinBackends GTK window and port constructed"); Log.Ln;
 restores:=0;
 Windows.dir.Open(w,doc,{},"ARM64 shared GTK2 backend",NIL,"",NIL);
 ASSERT(w.doc#NIL); ASSERT(w.frame#NIL); ASSERT(Windows.dir.First()#NIL);
 Pump;
 ASSERT(restores>0);
 Kernel.Collect;
 Log.String("LinBackends original document restored"); Log.Ln;
 Windows.dir.Close(w); Pump;
 ASSERT(backend.wnd=NIL);
 Log.String("Original LinBackends: directory, GTK window, document expose and close OK"); Log.Ln
END Run;
END NativeLinBackends.
