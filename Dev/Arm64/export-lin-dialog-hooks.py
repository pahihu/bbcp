#!/usr/bin/env python3
"""Extract original LinDialog GetSpecHook installation and method bodies."""
from pathlib import Path
from runpy import run_path
import sys

read = run_path(str(Path(__file__).with_name("export-foundation.py")))["read"]
repo = Path(__file__).resolve().parents[2]
source = read(repo / "Lin/Mod/Dialog.odc").replace("\ufffc", "")

def method(name):
    start = source.index("PROCEDURE (h: GetSpecHook) " + name)
    end = "END " + name + ";"
    return source[start:source.index(end, start)+len(end)].replace(
        name + "(", "LinDialogChooser." + name + "(")

methods = method("GetIntSpec") + "\n" + method("GetExtSpec")
out = """MODULE LinDialogHooks;
IMPORT Views, StdCmds, Stores, Files, Converters, Dialog, Services, LinDialogChooser;
TYPE GetSpecHook = POINTER TO RECORD (Views.GetSpecHook) END;
 StdGetHook = POINTER TO RECORD (Dialog.StdGetHook) END;
 CompleteAction = POINTER TO RECORD (Services.Action) a: Dialog.GetAction END;
""" + methods + """
(* StdCmds on non-Windows uses the asynchronous GetAction interface,
   rather than its synchronous GetSpecHook. Preserve deferred completion
   after the real native modal chooser has been closed. *)
PROCEDURE (a: CompleteAction) Do;
BEGIN a.a.Do END Do;

PROCEDURE Choose(mode: INTEGER; a: Dialog.GetAction);
VAR completion: CompleteAction;
BEGIN
 ASSERT(a#NIL);
 LinDialogChooser.GetFileSpecTitle(mode,a.title,a.loc,a.name);
 a.cancel:=a.loc=NIL;
 IF ~a.cancel THEN a.converterName:=a.selectConverter$ ELSE a.converterName:="" END;
 NEW(completion); completion.a:=a; Services.DoLater(completion,Services.now)
END Choose;

PROCEDURE (h: StdGetHook) GetLoc(a: Dialog.GetAction);
BEGIN Choose(LinDialogChooser.folder,a) END GetLoc;
PROCEDURE (h: StdGetHook) GetIntLocName(a: Dialog.GetAction);
BEGIN Choose(LinDialogChooser.open,a) END GetIntLocName;
PROCEDURE (h: StdGetHook) GetExtLocName(a: Dialog.GetAction);
BEGIN Choose(LinDialogChooser.save,a) END GetExtLocName;

PROCEDURE Install*;
VAR hook: GetSpecHook; std: StdGetHook;
BEGIN
 NEW(hook); Views.SetGetSpecHook(hook); StdCmds.SetGetSpecHook(hook);
 NEW(std); Dialog.SetStdGetHook(std)
END Install;
BEGIN Install
END LinDialogHooks.
"""
(Path(sys.argv[1]) / "LinDialogHooks.cp").write_text(out, encoding="utf-8")
