#!/usr/bin/env python3
"""Export original LinInit; only the isolated headless fixture changes event sources."""
from pathlib import Path
from runpy import run_path
import sys
read = run_path(str(Path(__file__).with_name("export-foundation.py")))["read"]
repo = Path(__file__).resolve().parents[2]
out = Path(sys.argv[1])
headless = len(sys.argv) == 3 and sys.argv[2] == "--headless-fixture"
assert len(sys.argv) == 2 or headless
s = read(repo / "Lin/Mod/Init.odc").replace("\ufffc", "")
def replace(old, new):
    global s
    assert s.count(old) == 1, old
    s = s.replace(old, new)

# Start GTK before the loader initializes the font, port and clipboard modules.
# The original LinGui did this in its module initializer; the shared exported
# LinGui exposes Start instead so that bootstrap-only clients need no display.
replace("SYSTEM, Kernel, Services, Log, Dialog, Converters, Loop, Meta,",
        "LinGuiStart, SYSTEM, Kernel, Services, Log, Dialog, Converters, Loop, LinInitConfig,")
# StdStdCFrames (the original control frames, Std/Mod/StdCFrames.odc) stays
# imported; port-original-modules.py compiles it before LinInit.
start = s.index("\tPROCEDURE SearchVar")
end = s.index("\tPROCEDURE Init;", start)
s = s[:start] + s[end:]
start = s.index('\t\tIF ~ SearchVar("appConfigProcedure"')
end = s.index("\n\t\tres_ := GLib.g_timeout_add", start)
s = s[:start] + "\t\tLinInitConfig.Configure;\n" + s[end:]
replace('\t\tm := Kernel.ThisMod("DevDebug");\n\t\tIF m = NIL THEN Kernel.LoadMod("StdDebug") END;',
        "\t\tLinInitConfig.InstallDebug;")
replace("VAR res_: INTEGER; m: Kernel.Module; configCmd: Kernel.Name;",
        "VAR source: GLib.guint; removed: GLib.gboolean;")
replace("res_ := GLib.g_timeout_add(Dialog.idlePeriod, Fake, 0);",
        "source := GLib.g_timeout_add(Dialog.idlePeriod, SYSTEM.ADR(Fake), 0); ASSERT(source#0);")
replace("Loop.Start(FetchEvent, ValidateWindows, ExitCondition);",
        "Loop.Start(FetchEvent, ValidateWindows, ExitCondition);\n        removed := GLib.g_source_remove(source); ASSERT(removed#0);")
if headless:
    # Use precisely the same GLib main context and the same original Loop,
    # but no GTK display. The existing headless fonts/ports exports are needed.
    replace("res_ := Gtk.gtk_main_iteration();", "res_ := GLib.g_main_context_iteration(NIL,1);")
    startup = "MODULE LinGuiStart; IMPORT LinGui; END LinGuiStart.\n"
else:
    startup = "MODULE LinGuiStart; IMPORT LinGui; BEGIN LinGui.Start END LinGuiStart.\n"
(out / "LinGuiStart.cp").write_text(startup, encoding="utf-8")
(out / "LinInit.cp").write_text(s, encoding="utf-8")
