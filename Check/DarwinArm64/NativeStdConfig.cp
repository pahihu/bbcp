MODULE NativeStdConfig;
IMPORT Kernel, Dialog, Ports, StdRegistry, Dates, Windows, StdWindows, StdConfig, StdTiles, StdGrids, StdCmds, StdMenus, Views, Services,
    LinDialog, LinBackends, StdLog, Gtk:=LinGtk2Gtk, Log:=DevCompilerLog;
TYPE ColorAction=POINTER TO RECORD (Dialog.GetColorAction) END;
PROCEDURE (a: ColorAction) Do;
BEGIN END Do;
PROCEDURE Pump;
VAR i,j: INTEGER;
BEGIN i:=0; WHILE Gtk.gtk_events_pending()&(i<500) DO j:=Gtk.gtk_main_iteration(); INC(i) END
END Pump;
PROCEDURE RunImpl(platform: BOOLEAN);
VAR w,root: Windows.Window; count: INTEGER; title: Views.Title; res: INTEGER; backend: LinBackends.Backend; color: ColorAction; found: BOOLEAN;
BEGIN
    ASSERT(StdRegistry.Ready()); ASSERT(Dialog.metricSystem);
    Dialog.appName:="BBCP ARM64";
    StdWindows.guardedCloseHook:=StdCmds.CloseThis;
    Log.String("calling original StdConfig.Setup"); Log.Ln;
    IF platform THEN
        Dialog.Call("LinInitConfig.Configure", "Failed to configure platform", res);
        ASSERT(res=0); ASSERT(Kernel.ThisLoadedMod("LinConfig")#NIL)
    ELSE StdConfig.Setup
    END;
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
    ASSERT(Dialog.getcolorhook#NIL);
    NEW(color); color.title:="Color witness";
    Dialog.GetCol(Ports.red,color); Pump;
    w:=Windows.dir.First(); found:=FALSE;
    WHILE w#NIL DO
        w.GetTitle(title); IF title="Color witness" THEN found:=TRUE END;
        w:=Windows.dir.Next(w)
    END;
    ASSERT(found); Kernel.Collect; Pump;
    Log.String("Original StdColorDialog hook opened"); Log.Ln;
    Log.String("Original StdConfig: tiled workspace and menu/status initialization OK"); Log.Ln
END RunImpl;
PROCEDURE Run*;
BEGIN RunImpl(FALSE) END Run;
PROCEDURE Platform*;
BEGIN RunImpl(TRUE) END Platform;
END NativeStdConfig.
