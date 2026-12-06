MODULE NativeStdMenus;
IMPORT Kernel, Dialog, Controllers, Views, StdDialog, StdMenuTool, StdMenus,
    LinDialog, Log:=DevCompilerLog;
TYPE Matcher = RECORD (StdMenuTool.ShortcutMatcher) END;
VAR called: INTEGER;

PROCEDURE Command*;
BEGIN INC(called) END Command;

PROCEDURE (VAR m: Matcher) Match(it: StdDialog.Item; code: INTEGER; mod: SET): BOOLEAN;
BEGIN RETURN (it#NIL)&(code=ORD("R"))&(Controllers.modify IN mod)
END Match;

PROCEDURE Run*;
VAR m: Matcher; it: StdDialog.Item; line: Views.View;
BEGIN
    LinDialog.Init;
    StdMenus.Install;
    ASSERT(StdMenuTool.dir#NIL);
    StdMenuTool.dir.Open("&File","");
    StdMenuTool.dir.AddItem("Run","NativeStdMenus.Command","^R","");
    StdMenuTool.dir.AddSeparator;
    StdMenuTool.dir.Close;
    StdMenuTool.dir.InitMenus;
    line:=StdMenus.NewMainLine(); ASSERT(line#NIL);
    it:=StdMenuTool.dir.FirstMatch(m); ASSERT(it#NIL);
    Kernel.Collect;
    called:=0; StdMenuTool.dir.Execute(it); ASSERT(called=1);
    Dialog.ShowParamStatus("menu ^0","ready","","");
    Log.String("Original StdMenus: directory, main line, shortcut lookup, command dispatch and status sink OK"); Log.Ln
END Run;
END NativeStdMenus.
