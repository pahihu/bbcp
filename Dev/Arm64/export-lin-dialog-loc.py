#!/usr/bin/env python3
"""Reuse the original LinDialog host locator hook, with native Files access."""
from pathlib import Path
from runpy import run_path
import sys

read = run_path(str(Path(__file__).with_name("export-foundation.py")))["read"]
repo = Path(__file__).resolve().parents[2]
source = read(repo / "Lin/Mod/Dialog.odc").replace("\ufffc", "")

def method(name):
    start = source.index("PROCEDURE (h: HostLocHook) " + name)
    end = "END " + name + ";"
    return source[start:source.index(end, start)+len(end)]

get = method("GetLocPath")
start = get.index("WITH loc:")
end = get.index("END\n", start)+3
get = get[:start]+'''IF NativePath(loc,path) THEN loc.res := 0
            ELSE path := ""; loc.res := 1
            END'''+get[end:]
check = method("CheckHostLoc").replace("loc IS HostFiles.Locator", "HostFiles.IsHostLoc(loc)")
out = """MODULE LinDialogLoc;
IMPORT SYSTEM, Dialog, Files, Utf, HostFiles := DarwinBootFiles,
       Native := DarwinLocatorNative;
TYPE HostLocHook = POINTER TO RECORD (Dialog.HostLocHook) END;

(* The boot filesystem stores paths relative to its process working directory.
   GTK file choosers need absolute paths. Resolve relative paths without
   changing the filesystem locator representation or the process directory. *)
PROCEDURE NativePath(loc: Files.Locator; OUT path: ARRAY OF CHAR): BOOLEAN;
VAR stored: Files.Name; cwd: ARRAY 4096 OF CHAR;
    bytes: ARRAY 4096 OF SHORTCHAR; n,m,i,res: INTEGER;
BEGIN
 ASSERT(LEN(path)>0); path:="";
 IF ~HostFiles.GetLocatorPath(loc,stored) THEN RETURN FALSE END;
 IF (stored#"") & (stored[0]="/") THEN
  IF LEN(stored$)>=LEN(path) THEN RETURN FALSE END;
  path:=stored$; RETURN TRUE
 END;
 IF Native.GetCwd(SYSTEM.ADR(bytes[0]),LEN(bytes))=0 THEN RETURN FALSE END;
 Utf.Utf8ToString(bytes,cwd,res);
 IF res#0 THEN RETURN FALSE END;
 n:=LEN(cwd$); m:=LEN(stored$);
 IF (n=0) OR (cwd[0]#"/") THEN RETURN FALSE END;
 IF (m>0)&(cwd[n-1]#"/") THEN
  IF n+1>=LEN(cwd) THEN RETURN FALSE END;
  cwd[n]:="/"; INC(n); cwd[n]:=0X
 END;
 IF n+m>=LEN(path) THEN RETURN FALSE END;
 FOR i:=0 TO n-1 DO path[i]:=cwd[i] END;
 FOR i:=0 TO m-1 DO path[n+i]:=stored[i] END;
 path[n+m]:=0X; RETURN TRUE
END NativePath;
""" + get + "\n\n" + check + """
PROCEDURE Install*;
VAR h: HostLocHook;
BEGIN NEW(h); Dialog.SetHostLocHook(h) END Install;
END LinDialogLoc.
"""
(Path(sys.argv[1]) / "LinDialogLoc.cp").write_text(out, encoding="utf-8")
