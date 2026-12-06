MODULE NativeMenuResources;
IMPORT Kernel, Dialog, Controllers, Views, Files, Converters, StdDialog, StdMenuTool, StdMenus, LinDialog, LinBackends,
    TextViews, Key:=LinGtk2Keysyms, Log:=DevCompilerLog;
TYPE Matcher = RECORD (StdMenuTool.ShortcutMatcher) command: Dialog.String; wanted: INTEGER END;
    Reporter = POINTER TO RECORD (Dialog.ShowHook) END;
VAR errors: INTEGER;
PROCEDURE (h: Reporter) ShowParamMsg(IN str,p0,p1,p2: ARRAY OF CHAR);
VAR mapped: ARRAY 512 OF CHAR;
BEGIN
  Dialog.MapParamString(str,p0,p1,p2,mapped);
  Log.String(mapped); Log.Ln; INC(errors)
END ShowParamMsg;
PROCEDURE (h: Reporter) ShowParamStatus(IN str,p0,p1,p2: ARRAY OF CHAR);
BEGIN END ShowParamStatus;
PROCEDURE (VAR m: Matcher) Match(it: StdDialog.Item; code: INTEGER; mod: SET): BOOLEAN;
BEGIN RETURN (it#NIL)&(code=m.wanted)&(it.string^$=m.command$)
END Match;
PROCEDURE Run*;
VAR m: Matcher; it: StdDialog.Item; line,v: Views.View; loc: Files.Locator; reporter: Reporter;
BEGIN
    LinDialog.Init; NEW(reporter); Dialog.SetShowHook(reporter);
    StdMenus.Install;
    Converters.Register("StdDocuments.ImportDocument","StdDocuments.ExportDocument","","odc",{});
    loc:=Files.dir.This("System/Rsrc");
    Log.String("opening actual menu resource"); Log.Ln;
    v:=Views.OldView(loc,"Menus"); ASSERT(v#NIL); ASSERT(v IS TextViews.View); ASSERT(v(TextViews.View).ThisModel().Length()>1000);
    Log.String("actual resource opened"); Log.Ln;
    StdMenuTool.UpdateAllMenus;
    ASSERT(errors=0);
    Log.String("menu resources parsed"); Log.Ln;
    m.command:="StdCmds.New"; m.wanted:=ORD("N");
    it:=StdMenuTool.dir.FirstMatch(m); ASSERT(it#NIL);
    m.command:="DevBrowser.ShowInterface('@c')"; m.wanted:=ORD("D");
    it:=StdMenuTool.dir.FirstMatch(m); ASSERT(it#NIL);
    m.command:="StdTiles.ToggleSub"; m.wanted:=Key.GDK_F1+1;
    it:=StdMenuTool.dir.FirstMatch(m); ASSERT(it#NIL);
    line:=StdMenus.NewMainLine(); ASSERT(line#NIL);
    Kernel.Collect;
    Log.String("Original menu resources: ODC import, wildcard includes, command and shortcut lookup OK"); Log.Ln
END Run;
END NativeMenuResources.
