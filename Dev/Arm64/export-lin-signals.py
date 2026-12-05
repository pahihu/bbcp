#!/usr/bin/env python3
"""Export shared GTK2 signal utilities and keys without editing ODC files."""
from pathlib import Path
from runpy import run_path
import sys
read = run_path(str(Path(__file__).with_name("export-foundation.py")))["read"]
repo = Path(__file__).resolve().parents[2]
out = Path(sys.argv[1])
out.mkdir(parents=True, exist_ok=True)
for name in ("Gtk2Util", "Gtk2Keysyms"):
    source = read(repo / "Lin/Mod" / (name + ".odc")).replace("\ufffc", "")
    if name == "Gtk2Util":
        # CP wrappers have ordinary bounded array views; the compiler
        # decays the name only at the C call. Handler IDs are gulong.
        assert source.count("String = ARRAY [untagged] OF SHORTCHAR;") == 1
        source = source.replace("String = ARRAY [untagged] OF SHORTCHAR;", "String = ARRAY OF SHORTCHAR;")
        assert source.count("func_data: SYSTEM.ADDRESS): INTEGER;") == 2
        source = source.replace("func_data: SYSTEM.ADDRESS): INTEGER;", "func_data: SYSTEM.ADDRESS): SYSTEM.ADDRESS;")
        # The wrappers are invoked from CP, not registered as callbacks.
        assert source.count("PROCEDURE [ccall] gtk_signal_handler_") == 2
        source = source.replace("PROCEDURE [ccall] gtk_signal_handler_", "PROCEDURE gtk_signal_handler_")
        # GTK's compatibility macro uses action 2 for unblock, 1 for block.
        anchor = "PROCEDURE gtk_signal_handler_unblock_by_func*"
        head, tail = source.split(anchor, 1)
        assert tail.count("{3,4},1)") == 1
        source = head + anchor + tail.replace("{3,4},1)", "{3,4},2)")
        end = "END LinGtk2Util."
        assert source.count(end) == 1
        source = source.replace(end, """
    PROCEDURE gtk_signal_disconnect_by_func* (object: Gtk.GtkObject;
        func: Gtk.GtkSignalFunc; data: SYSTEM.ADDRESS);
    BEGIN Gtk.gtk_signal_compat_matched(object, func, data, {3,4},0)
    END gtk_signal_disconnect_by_func;

""" + end)
    (out / ("Lin" + name + ".cp")).write_text(source, encoding="utf-8")
