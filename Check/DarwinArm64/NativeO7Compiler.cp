MODULE NativeO7Compiler;
(* O7 sources are supplied externally; no modified O7 modules are required. *)
IMPORT NativeTestFonts, TextModels, StdWindows, Dialog, LinDialogLoc, Converters,
 DevCommanders, O7ARMv6MP, O7S, Log:=DevCompilerLog;
TYPE Reporter = POINTER TO RECORD (Dialog.ShowHook) END;
PROCEDURE (h: Reporter) ShowParamMsg(IN s,p0,p1,p2: ARRAY OF CHAR);
BEGIN Log.String(s); Log.Ln END ShowParamMsg;
PROCEDURE (h: Reporter) ShowParamStatus(IN s,p0,p1,p2: ARRAY OF CHAR);
BEGIN Log.String(s); Log.Ln END ShowParamStatus;
PROCEDURE Run*;
VAR h: Reporter; p: DevCommanders.Par; t: TextModels.Model; error: BOOLEAN;
BEGIN
 StdWindows.Init; LinDialogLoc.Install; NEW(h); Dialog.SetShowHook(h);
 Converters.Register("StdDocuments.ImportDocument","StdDocuments.ExportDocument","","odc",{});
 NEW(p); p.text:=TextModels.dir.NewFromString("MicroCRC16CCITT1021/s");
 p.beg:=0; p.end:=p.text.Length(); DevCommanders.par:=p;
 O7ARMv6MP.Compile;
 ASSERT((DevCommanders.par=NIL)&(O7S.errcnt=0));
 Log.String("O7ARMv6MP.Compile MicroCRC16CCITT1021/s OK"); Log.Ln;
 t:=TextModels.dir.NewFromString("MODULE Smoke; VAR n*: INTEGER; BEGIN n:=42 END Smoke.");
 O7ARMv6MP.CompileText(t,0,error); ASSERT(~error);
 Log.String("O7ARMv6MP.CompileText Smoke OK"); Log.Ln
END Run;
END NativeO7Compiler.
