MODULE NativeInterpreterMenus;
IMPORT Kernel, Dialog, Controllers, Views, StdDialog, StdMenus, StdMenuTool,
    StdInterpreter, LinDialog, Log:=DevCompilerLog;
TYPE Matcher = RECORD (StdMenuTool.ShortcutMatcher) END;
VAR calls: INTEGER;
PROCEDURE Command*(n: INTEGER; IN text: ARRAY OF CHAR);
BEGIN
    ASSERT((n=42)&(text="menu argument")); INC(calls)
END Command;
PROCEDURE Guard*(n: INTEGER; VAR par: Dialog.Par);
BEGIN par.disabled:=n#42; par.checked:=n=42 END Guard;
PROCEDURE (VAR m: Matcher) Match(it: StdDialog.Item; code: INTEGER; mod: SET): BOOLEAN;
BEGIN RETURN (it#NIL)&(code=ORD("R"))&(Controllers.modify IN mod)
END Match;
PROCEDURE Run*;
VAR m: Matcher; it: StdDialog.Item; line: Views.View; par: Dialog.Par; failed,ok: BOOLEAN;
BEGIN
    LinDialog.Init; StdMenus.Install;
    StdMenuTool.dir.Open("&File","");
    StdMenuTool.dir.AddItem("Run","NativeInterpreterMenus.Command(42,'menu argument')","^R","NativeInterpreterMenus.Guard(42)");
    StdMenuTool.dir.Close; StdMenuTool.dir.InitMenus;
    line:=StdMenus.NewMainLine(); ASSERT(line#NIL);
    it:=StdMenuTool.dir.FirstMatch(m); ASSERT(it#NIL);
    StdDialog.CheckFilter(it,failed,ok,par); ASSERT(ok&~failed&~par.disabled&par.checked);
    Kernel.Collect;
    calls:=0; StdMenuTool.dir.Execute(it); ASSERT(calls=1);
    Log.String("Original menu interpreter: parameterized guard and command dispatch OK"); Log.Ln
END Run;
END NativeInterpreterMenus.
