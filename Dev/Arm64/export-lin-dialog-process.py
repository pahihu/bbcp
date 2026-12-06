#!/usr/bin/env python3
"""Shared LinDialog external-process hooks using GLib's Unix process API."""
from pathlib import Path
from runpy import run_path
import sys

read = run_path(str(Path(__file__).with_name("export-foundation.py")))["read"]
repo = Path(__file__).resolve().parents[2]
source = read(repo / "Lin/Mod/Dialog.odc")
def proc(prefix, name):
    start = source.index("PROCEDURE " + prefix + name + "* (")
    end = "END " + name + ";"
    return source[start:source.index(end,start)+len(end)]

out = """MODULE LinDialogProcess;
IMPORT SYSTEM, Dialog, Services, Utf, GLib:=LinGtk2GLib, Gdk:=LinGtk2Gdk,
    Host:=DarwinProcessNative, Log:=DevCompilerLog;
TYPE ExtCallHook = POINTER TO RECORD (Dialog.ExtCallHook) END;
    BeepHook = POINTER TO RECORD (Dialog.BeepHook) END;
    ChildCompleteAction = POINTER TO RECORD
        pid: INTEGER; callback: Services.Action; next: ChildCompleteAction
    END;
VAR children: ChildCompleteAction;

(* GLib reaps the child on the GTK event-loop thread; retain the CP
   callback through a traced list until it is queued in Services. *)
PROCEDURE [ccall] ChildComplete(pid,status: INTEGER; data: SYSTEM.ADDRESS);
VAR a,prev: ChildCompleteAction;
BEGIN
    a:=children; prev:=NIL;
    WHILE (a#NIL)&(a.pid#pid) DO prev:=a; a:=a.next END;
    ASSERT(a#NIL);
    IF prev=NIL THEN children:=a.next ELSE prev.next:=a.next END;
    GLib.g_spawn_close_pid(pid);
    IF a.callback#NIL THEN Services.DoLater(a.callback,Services.now) END
END ChildComplete;

PROCEDURE Spawn(IN program,option,arg: ARRAY OF CHAR; shell: BOOLEAN; callback: Services.Action): BOOLEAN;
VAR p,o,s: POINTER TO ARRAY OF SHORTCHAR;
    argv: ARRAY 4 OF SYSTEM.ADDRESS;
    a: ChildCompleteAction; error: GLib.GError;
    res,i,pid: INTEGER; source: GLib.guint;
BEGIN
    NEW(p,LEN(program$)*4+1); Utf.StringToUtf8(program,p^,res);
    IF res#0 THEN RETURN FALSE END;
    NEW(o,LEN(option$)*4+1); Utf.StringToUtf8(option,o^,res);
    IF res#0 THEN RETURN FALSE END;
    NEW(s,LEN(arg$)*4+1); Utf.StringToUtf8(arg,s^,res);
    IF res#0 THEN RETURN FALSE END;
    IF shell THEN
        i:=0; WHILE s[i]#0X DO IF s[i]=0DX THEN s[i]:=0AX END; INC(i) END
    END;
    argv[0]:=SYSTEM.ADR(p[0]);
    IF option#"" THEN
        argv[1]:=SYSTEM.ADR(o[0]); argv[2]:=SYSTEM.ADR(s[0]); argv[3]:=0
    ELSE argv[1]:=SYSTEM.ADR(s[0]); argv[2]:=0
    END;
    NEW(a); error:=NIL;
    res:=GLib.g_spawn_async(0,SYSTEM.ADR(argv[0]),0,
        GLib.G_SPAWN_DO_NOT_REAP_CHILD+GLib.G_SPAWN_SEARCH_PATH,0,0,pid,error);
    IF res=0 THEN
        IF error#NIL THEN GLib.g_error_free(error) END;
        Log.String("External program could not be started"); Log.Ln;
        RETURN FALSE
    END;
    a.pid:=pid; a.callback:=callback; a.next:=children; children:=a;
    source:=GLib.g_child_watch_add(pid,SYSTEM.ADR(ChildComplete),0);
    ASSERT(source#0);
    RETURN TRUE
END Spawn;

PROCEDURE RunExternalAndCallback*(IN cmd: ARRAY OF CHAR; callback: Services.Action);
VAR ok: BOOLEAN;
BEGIN ok:=Spawn("/bin/sh","-c",cmd,TRUE,callback)
END RunExternalAndCallback;

PROCEDURE OpenExternal*(IN fileName: ARRAY OF CHAR);
VAR buf: ARRAY 2048 OF SHORTCHAR; ok: BOOLEAN; i: INTEGER; path: POINTER TO ARRAY OF CHAR;
BEGIN
    IF fileName="" THEN RETURN END;
    (* uname's first field is the system name on Darwin and Linux.
       A relative filename beginning with '-' must not be an option. *)
    NEW(path,LEN(fileName$)+3);
    IF fileName[0]="-" THEN
        path[0]:="."; path[1]:="/"; i:=0;
        WHILE fileName[i]#0X DO path[i+2]:=fileName[i]; INC(i) END;
        path[i+2]:=0X
    ELSE path^:=fileName$ END;
    IF (Host.Uname(SYSTEM.ADR(buf[0]))=0)&(buf$="Darwin") THEN
        ok:=Spawn("/usr/bin/open","--",path^,FALSE,NIL)
    ELSE ok:=Spawn("xdg-open","",path^,FALSE,NIL)
    END
END OpenExternal;

""" + proc("", "RunExternal") + "\n\n" + proc("(h: ExtCallHook) ", "RunExternal") + """
PROCEDURE (h: ExtCallHook) OpenExternal*(IN fileName: ARRAY OF CHAR);
BEGIN OpenExternal(fileName)
END OpenExternal;

PROCEDURE (h: BeepHook) Beep;
BEGIN Gdk.gdk_beep
END Beep;

PROCEDURE Pending*(): BOOLEAN;
BEGIN RETURN children#NIL END Pending;

PROCEDURE Install*;
VAR ext: ExtCallHook; beep: BeepHook;
BEGIN
    NEW(ext); Dialog.SetExtCallHook(ext);
    NEW(beep); Dialog.SetBeepHook(beep)
END Install;

BEGIN Install
END LinDialogProcess.
"""
(Path(sys.argv[1]) / "LinDialogProcess.cp").write_text("\n".join(line.rstrip() for line in out.splitlines())+"\n", encoding="utf-8")
