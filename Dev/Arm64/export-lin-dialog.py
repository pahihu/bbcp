#!/usr/bin/env python3
"""Compose the shared LinDialog hooks after GTK and the font directory exist."""
from pathlib import Path
from runpy import run_path
import sys

read = run_path(str(Path(__file__).with_name("export-foundation.py")))["read"]
source = read(Path(__file__).resolve().parents[2] / "Lin/Mod/Dialog.odc")
start = source.index("PROCEDURE (hook: DialogGetParHook) GetPar")
end = source.index("END GetPar;", start) + len("END GetPar;")
out = """MODULE LinDialog;
IMPORT Dialog, Files, Stores, Converters, Services, HostEnv:=LinEnv,
    LinDialogLoc, LinDialogChooser, LinDialogHooks, LinDialogMessages, LinDialogProcess, StdMenus;
TYPE DialogGetParHook = POINTER TO RECORD (Dialog.GetParHook) END;
""" + source[start:end] + """

PROCEDURE GetIntSpec*(VAR loc: Files.Locator; VAR name: Files.Name; VAR conv: Converters.Converter);
BEGIN LinDialogChooser.GetIntSpec(loc,name,conv) END GetIntSpec;
PROCEDURE GetExtSpec*(s: Stores.Store; VAR loc: Files.Locator; VAR name: Files.Name; VAR conv: Converters.Converter);
BEGIN LinDialogChooser.GetExtSpec(s,loc,name,conv) END GetExtSpec;
PROCEDURE RunExternalAndCallback*(IN cmd: ARRAY OF CHAR; callback: Services.Action);
BEGIN LinDialogProcess.RunExternalAndCallback(cmd,callback) END RunExternalAndCallback;
PROCEDURE RunExternal*(IN cmd: ARRAY OF CHAR);
BEGIN LinDialogProcess.RunExternal(cmd) END RunExternal;

PROCEDURE Init*;
VAR hook: DialogGetParHook; res: INTEGER;
BEGIN
    (* Use the existing Unix framework platform branch, not Windows. *)
    Dialog.platform:=Dialog.linux;
    HostEnv.GetPar("PAR",Dialog.commandLinePars,res);
    LinDialogLoc.Install; LinDialogHooks.Install; LinDialogMessages.Install;
    LinDialogMessages.SetStatusSink(StdMenus.SetStatus);
    NEW(hook); Dialog.SetGetParHook(hook);
    LinDialogProcess.Install
END Init;

BEGIN Init
END LinDialog.
"""
(Path(sys.argv[1]) / "LinDialog.cp").write_text(out, encoding="utf-8")
