MODULE DarwinGuiNative;
(* Native CP event-loop witness, not the full BlackBox desktop. *)
IMPORT SYSTEM, G:=DarwinGtk2Native, O:=DarwinGObjectNative, Kernel, Log:=DevCompilerLog;
VAR window: SYSTEM.ADDRESS; running: BOOLEAN;

PROCEDURE [ccall] Closed(widget,data: SYSTEM.ADDRESS);
BEGIN
 ASSERT(widget=window); window:=0;
 IF running THEN G.MainQuit END
END Closed;

PROCEDURE [ccall] Clicked(widget,data: SYSTEM.ADDRESS);
BEGIN
 ASSERT(data=window); G.Destroy(window)
END Clicked;

PROCEDURE Run*;
 VAR button: SYSTEM.ADDRESS; id: LONGINT;
     title,label,closeSignal,clickSignal: ARRAY 64 OF SHORTCHAR;
BEGIN
 ASSERT(window=0);
 IF G.InitCheck(0,0)=0 THEN
  Log.String("GTK2 display initialization failed"); Log.Ln; Kernel.Quit(1); RETURN
 END;
 title:="BBCP native ARM64"; label:="Close";
 closeSignal:="destroy"; clickSignal:="clicked";
 window:=G.WindowNew(0); ASSERT(window#0);
 G.SetTitle(window,SYSTEM.ADR(title)); G.SetDefaultSize(window,420,200);
 button:=G.ButtonNew(SYSTEM.ADR(label)); ASSERT(button#0);
 G.Add(window,button);
 id:=O.Connect(window,SYSTEM.ADR(closeSignal),SYSTEM.ADR(Closed),0,0,0); ASSERT(id#0);
 id:=O.Connect(button,SYSTEM.ADR(clickSignal),SYSTEM.ADR(Clicked),window,0,0); ASSERT(id#0);
 G.ShowAll(window);
 IF window#0 THEN running:=TRUE; G.Main; running:=FALSE END;
 IF window#0 THEN G.Destroy(window) END;
 ASSERT(window=0);
 Log.String("Native GTK2 event loop closed"); Log.Ln
END Run;
END DarwinGuiNative.
