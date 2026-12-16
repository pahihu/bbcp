MODULE NativeO7Caught;
IMPORT Kernel, Services, NativeTestFonts, LinInitConfig, TextModels, StdWindows, Dialog,
 LinDialogLoc, Converters, DevCommanders, O7ARMv6MP, DevCompilerLog;
TYPE Reporter = POINTER TO RECORD (Dialog.ShowHook) END;
     SignalAction = RECORD (Services.SafeAction) END;
PROCEDURE (h: Reporter) ShowParamMsg(IN s,p0,p1,p2: ARRAY OF CHAR);
BEGIN DevCompilerLog.String(s); DevCompilerLog.Ln END ShowParamMsg;
PROCEDURE (h: Reporter) ShowParamStatus(IN s,p0,p1,p2: ARRAY OF CHAR);
BEGIN DevCompilerLog.String(s); DevCompilerLog.Ln END ShowParamStatus;
PROCEDURE (VAR a: SignalAction) Do;
BEGIN O7ARMv6MP.Compile END Do;
PROCEDURE Run*;
VAR h: Reporter; p: DevCommanders.Par; traps: INTEGER; action: SignalAction;
BEGIN
 StdWindows.Init; LinDialogLoc.Install; NEW(h); Dialog.SetShowHook(h);
 LinInitConfig.InstallDebug;
 Converters.Register("StdDocuments.ImportDocument","StdDocuments.ExportDocument","","odc",{});
 NEW(p); p.text:=TextModels.dir.NewFromString("MicroCRC16CCITT1021/s");
 p.beg:=0; p.end:=p.text.Length(); DevCommanders.par:=p;
 traps:=Kernel.trapCount;
 Services.Try(action);
 ASSERT(action.trapped & (Kernel.trapCount=traps+1));
 ASSERT(Kernel.err=134);
 (* This fixture supplied par directly, not through the Commander view. *)
 DevCommanders.par:=NIL;
 DevCompilerLog.String("Exact original O7 command: trap 134 caught by startup viewer, execution continued"); DevCompilerLog.Ln
END Run;
END NativeO7Caught.
