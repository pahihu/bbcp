MODULE NativeStdConfig;
IMPORT Kernel, Dialog, Windows, StdWindows, StdConfig, StdTiles, StdGrids, StdCmds, StdMenus, Views, Services,
    LinDialog, LinBackends, StdLog, Gtk:=LinGtk2Gtk, Log:=DevCompilerLog;
PROCEDURE Pump;
VAR i,j: INTEGER;
BEGIN i:=0; WHILE Gtk.gtk_events_pending()&(i<500) DO j:=Gtk.gtk_main_iteration(); INC(i) END
END Pump;
PROCEDURE Run*;
VAR w,root: Windows.Window; count: INTEGER; title: Views.Title; backend: LinBackends.Backend;
BEGIN
    Dialog.appName:="BBCP ARM64";
    StdWindows.guardedCloseHook:=StdCmds.CloseThis;
    Log.String("calling original StdConfig.Setup"); Log.Ln;
    StdConfig.Setup;
    Log.String("original StdConfig.Setup returned"); Log.Ln;
    w:=Windows.dir.First(); count:=0; root:=NIL;
    WHILE w#NIL DO
        INC(count);
        IF w.doc.ThisView() IS StdGrids.View THEN root:=w END;
        w:=Windows.dir.Next(w)
    END;
    ASSERT(root#NIL); ASSERT(root IS StdWindows.Window); ASSERT(root.frame#NIL);
    ASSERT(StdGrids.Len(root.doc.ThisView()(StdGrids.View))=2);
    ASSERT(root(StdWindows.Window).backend IS LinBackends.Backend);
    backend:=root(StdWindows.Window).backend(LinBackends.Backend);
    ASSERT(backend.wnd#NIL); ASSERT(Gtk.gtk_widget_get_visible(backend.wnd)#0);
    root.GetTitle(title); ASSERT(title="BBCP ARM64");
    Dialog.ShowParamStatus("Workspace ^0","ready","","");
    Log.String("windows: "); Log.Int(count); Log.Ln; ASSERT(count>=2);
    Pump; Services.actionHook.Step; StdWindows.Validate(NIL); Pump;
    Kernel.Collect;
    Services.actionHook.Step; StdWindows.Validate(NIL); Pump;
    ASSERT(backend.wnd#NIL); ASSERT(Gtk.gtk_widget_get_visible(backend.wnd)#0);
    Log.String("Original StdConfig: tiled workspace and menu/status initialization OK"); Log.Ln
END Run;
END NativeStdConfig.
