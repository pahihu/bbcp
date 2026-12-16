#!/usr/bin/env python3
"""Export LinConfig and the configuration phase of original LinInit."""
from pathlib import Path
from runpy import run_path
import sys

read = run_path(str(Path(__file__).with_name("export-foundation.py")))["read"]
repo = Path(__file__).resolve().parents[2]
out = Path(sys.argv[1])
source = read(repo / "Lin/Mod/Config.odc").replace("\ufffc", "")
(out / "LinConfig.cp").write_text(source, encoding="utf-8")

# Factor the original configuration phase out of LinInit so it can be
# exercised without entering the graphical event loop. The final startup
# module can call Configure after its original initialization sequence.
source = read(repo / "Lin/Mod/Init.odc").replace("\ufffc", "")
search = source[source.index("\tPROCEDURE SearchVar"):source.index("\tPROCEDURE Init;")]
# Decode the UTF-8 module name through the original Kernel API.
assert search.count("Meta.Lookup(m.name$, module)") == 1
search = search.replace("Meta.Lookup(m.name$, module)", "Kernel.GetModName(m, modName); Meta.Lookup(modName, module)")
search = search.replace("ok: BOOLEAN;", "ok: BOOLEAN; modName: Kernel.Name;")
start = source.index('\t\tIF ~ SearchVar("appConfigProcedure"')
end = source.index("\n\t\tres_ := GLib.g_timeout_add", start)
phase = source[start:end]
select, commands = phase.split('\n\t\tDialog.Call("LinConfig.SetupBefore"', 1)
commands = '\t\tDialog.Call("LinConfig.SetupBefore"' + commands
old = '"Failed to call " + configCmd'
assert commands.count(old) == 1
commands = commands.replace(old, "message")
(out / "LinInitConfig.cp").write_text("""MODULE LinInitConfig;
IMPORT Kernel, Meta, Dialog;
""" + search + """
    PROCEDURE InstallDebug*;
    BEGIN
        (* DevDebug is optional and its ARM64 build deliberately does not
           install the legacy viewer. Always initialize StdDebug, even
           when DevDebug loaded successfully. *)
        Kernel.LoadMod("DevDebug");
        Kernel.LoadMod("StdDebug")
    END InstallDebug;

    PROCEDURE Select*(OUT configCmd: Kernel.Name);
    BEGIN
""" + select + """
    END Select;

    PROCEDURE Configure*;
        VAR configCmd: Kernel.Name; res_, i,j: INTEGER; message: ARRAY 512 OF CHAR;
            prefix: ARRAY 32 OF CHAR;
    BEGIN
        Select(configCmd);
        prefix := "Failed to call "; i:=0; j:=0;
        WHILE prefix[i]#0X DO message[i]:=prefix[i]; INC(i) END;
        WHILE configCmd[j]#0X DO message[i]:=configCmd[j]; INC(i); INC(j) END;
        message[i]:=0X;
""" + commands + """
    END Configure;
END LinInitConfig.
""", encoding="utf-8")
