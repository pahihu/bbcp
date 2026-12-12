MODULE NativeStdDebug;
IMPORT NativeTestFonts, SYSTEM, Kernel, Dialog, Services, StdDebug, Views, Files,
 Converters, Documents, TextViews, NativeStdDebugProbe, Log := DevCompilerLog;

TYPE Hook = POINTER TO RECORD (Views.ViewHook) END;
VAR opened, checked: INTEGER; completed, values: BOOLEAN;

PROCEDURE (h: Hook) OldView(loc: Files.Locator; VAR name: Files.Name;
 VAR conv: Converters.Converter): Views.View;
BEGIN
 HALT(100); RETURN NIL
END OldView;

PROCEDURE (h: Hook) RegisterView(v: Views.View; loc: Files.Locator;
 name: Files.Name; conv: Converters.Converter);
BEGIN
 HALT(100)
END RegisterView;

PROCEDURE (h: Hook) Open(v: Views.View; title: ARRAY OF CHAR; loc: Files.Locator;
 name: Files.Name; conv: Converters.Converter;
 asTool, asAux, noResize, allowDuplicates, neverDirty: BOOLEAN);
 VAR expected: Views.Title; textView: Views.View;
BEGIN
 ASSERT(v IS Documents.Document);
 textView := v(Documents.Document).ThisView(); ASSERT(textView IS TextViews.View);
 Dialog.MapString("#Dev:Trap", expected);
 ASSERT((title = expected) & (loc = NIL) & (conv = NIL) & (name = ""));
 ASSERT(asAux & allowDuplicates & neverDirty & ~asTool & ~noResize);
 INC(opened);
 NativeStdDebugProbe.CheckText(textView(TextViews.View).ThisModel(), values);
 INC(checked);
 IF opened = 1 THEN HALT(88) END
END Open;

PROCEDURE Step(a, b, c: SYSTEM.ADDRESS);
BEGIN
 Services.actionHook.Step;
 completed := TRUE
END Step;

PROCEDURE Run*;
 VAR hook: Hook;
BEGIN
 NEW(hook); Views.SetViewHook(hook);
 NativeStdDebugProbe.Trigger;
 ASSERT(opened = 0);
 Kernel.Collect;
 completed := FALSE;
 Kernel.Try(Step, 0, 0, 0);
 ASSERT(completed & (opened = 1) & (checked = 1));
 (* The failed open must clear the guard so the next trap can be reported. *)
 NativeStdDebugProbe.Trigger;
 ASSERT(opened = 1);
 Kernel.Collect;
 completed := FALSE;
 Kernel.Try(Step, 0, 0, 0);
 IF ~completed OR (opened # 2) OR (checked # 2) THEN
  Log.String("StdDebug: second open failed, opens = "); Log.Int(opened); Log.Ln;
  Kernel.Quit(1)
 END;
 Views.SetViewHook(NIL);
 Log.String("StdDebug: deferred trap view, captured frame text and recovery after failed open OK"); Log.Ln
END Run;

PROCEDURE RunValues*;
BEGIN
 values := TRUE; Run;
 Log.String("StdDebug: saved scalar locals and parameters displayed"); Log.Ln
END RunValues;

END NativeStdDebug.
