#!/usr/bin/env python3
"""Prepare original shared GUI backend dependencies for native ARM64."""
from pathlib import Path
from runpy import run_path
import sys
read = run_path(str(Path(__file__).with_name("export-foundation.py")))["read"]
repo = Path(__file__).resolve().parents[2]
out = Path(sys.argv[1])
out.mkdir(parents=True, exist_ok=True)
for d, n in (("System","Console"), ("Std","Dialog"), ("Std","Api"), ("Std","Cmds"),
             ("Std","Links"), ("Std","MenuTool"), ("Lin","FileDrops"), ("Lin","Backends")):
    name = n if d == "System" else d+n
    source = read(repo / d / "Mod" / (n + ".odc")).replace("\ufffc", "")
    end = "END " + name + "."
    assert source.count(end) == 1
    source = source[:source.index(end)+len(end)] + "\n"
    if name == "StdDialog":
        # Dynamic concatenation is not yet in the native backend.
        # Construct exactly sized GC-owned path strings as in StdWindows.
        anchor = "\tPROCEDURE OpenPrefDialog*;"
        assert source.count(anchor) == 1
        source = source.replace("\tTYPE", "\tTYPE PreferencePath = POINTER TO ARRAY OF CHAR;\n", 1)
        source = source.replace(anchor, """    PROCEDURE PrefPath(IN base: ARRAY OF CHAR): PreferencePath;
        VAR p: PreferencePath; i,j: INTEGER;
    BEGIN
        NEW(p,LEN(base$)+LEN(Dialog.language$)+1);
        i:=0; WHILE base[i]#0X DO p[i]:=base[i]; INC(i) END;
        j:=0; WHILE Dialog.language[j]#0X DO p[i]:=Dialog.language[j]; INC(i); INC(j) END;
        p[i]:=0X; RETURN p
    END PrefPath;

""" + anchor)
        old = "PROCEDURE PrefOk*;\n\t\tVAR res: INTEGER;"
        assert source.count(old) == 1
        source = source.replace(old, old + " lang: Dialog.Language;")
        old = "Dialog.SetLanguage(prefs.language.item$, Dialog.persistent)"
        assert source.count(old) == 1
        source = source.replace(old, "lang := prefs.language.item$; Dialog.SetLanguage(lang, Dialog.persistent)")
        for base in ("Std", "Win"):
            old = f'"{base}/Rsrc/"+Dialog.language'
            assert source.count(old) == 1
            source = source.replace(old, f'PrefPath("{base}/Rsrc/")^')
    if name in ("StdCmds", "StdMenuTool"):
        source = source.replace("\tTYPE", "\tTYPE Joined = POINTER TO ARRAY OF CHAR;\n", 1)
        # Copy first, then assign, preserving aliasing in name := name + ...
        anchor = "\tPROCEDURE"
        assert anchor in source
        source = source.replace(anchor, """    PROCEDURE Join3(IN a,b,c: ARRAY OF CHAR): Joined;
        VAR p: Joined; i: INTEGER;
        PROCEDURE Copy(IN x: ARRAY OF CHAR);
            VAR j: INTEGER;
        BEGIN j:=0; WHILE x[j]#0X DO p[i]:=x[j]; INC(i); INC(j) END
        END Copy;
    BEGIN
        NEW(p,LEN(a$)+LEN(b$)+LEN(c$)+1); i:=0;
        Copy(a); Copy(b); Copy(c); p[i]:=0X; RETURN p
    END Join3;

""" + anchor, 1)
        edits = (
            ('name := name + "." + a.type', 'name := Join3(name,".",a.type)^$', 2),
            ('key := "#System:" + name', 'key := Join3("#System:","",name)^$', 1),
            ('key := key + name', 'key := Join3(key,"",name)^$', 1),
        ) if name == "StdCmds" else (
            ("""cmd := "StdCmds.OpenDoc('" + path + "')" """.rstrip(), """cmd := Join3("StdCmds.OpenDoc('",path,"')")^$""", 1),
            ('sub.name + "/" + rsrcDir + "/" + menuFile', 'Join3(sub.name,"/",Join3(rsrcDir,"/",menuFile)^)^$', 1),
            ('s.string + "/" + rsrcDir + "/" + menuFile', 'Join3(s.string,"/",Join3(rsrcDir,"/",menuFile)^)^$', 1),
        )
        for old,new,count in edits:
            assert source.count(old) == count, old
            source = source.replace(old,new)
    if name == "StdCmds":
        # SaveWindow's established locator/name is already user-approved.
        # Save As and SaveCopyAs retain their existing no-overwrite policy.
        a = source.index("PROCEDURE SaveWindow (")
        b = source.index("END SaveWindow;", a)
        block = source[a:b]
        old = "Converters.Export(loc, name, conv, v);"
        assert block.count(old) == 1
        source = source[:a] + block.replace(old, """DevCompilerLog.String("SAVE: "); DevCompilerLog.String(name);
                    DevCompilerLog.String(" rename=");
                    IF rename THEN DevCompilerLog.String("TRUE") ELSE DevCompilerLog.String("FALSE") END;
                    DevCompilerLog.Ln;
                    Converters.ExportWithPolicy(loc, name, conv, v, rename);
                    DevCompilerLog.String("SAVE result="); DevCompilerLog.Int(loc.res);
                    DevCompilerLog.Ln;""") + source[b:]
        assert source.count("IMPORT Kernel,") == 1
        source = source.replace("IMPORT Kernel,", "IMPORT DevCompilerLog, Kernel,", 1)
    if name == "LinBackends":
        old = "adr: SYSTEM.ADDRESS): SYSTEM.ADDRESS;"
        assert source.count(old) == 1
        source = source.replace(old, "adr: SYSTEM.ADDRESS): INTEGER;")
        old = "IF get # NIL THEN e := get(Gdk.GdkEventConfigure) END;"
        assert source.count(old) == 1
        source = source.replace(old, "IF get # NIL THEN ASSERT(get.type = Gdk.GDK_CONFIGURE); e := SYSTEM.VAL(Gdk.GdkEventConfigure, get) END;")
        old = "SYSTEM.VAL(INTEGER, StdMenuTool.encodeShortcut)"
        assert source.count(old) == 1
        source = source.replace(old, "SYSTEM.VAL(SYSTEM.ADDRESS, StdMenuTool.encodeShortcut)")
    if name == "LinFileDrops":
        old = "VAR ignored: INTEGER;"
        assert source.count(old) == 1
        source = source.replace(old, "VAR ignored: SYSTEM.ADDRESS;")
    (out / (name + ".cp")).write_text(source, encoding="utf-8")
