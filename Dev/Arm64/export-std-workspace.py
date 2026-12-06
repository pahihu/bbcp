#!/usr/bin/env python3
"""Prepare the original shared tiled workspace and logging implementation."""
from pathlib import Path
from runpy import run_path
import sys

read = run_path(str(Path(__file__).with_name("export-foundation.py")))["read"]
repo = Path(__file__).resolve().parents[2]
out = Path(sys.argv[1])

def replace(source, old, new):
    assert source.count(old) == 1, old
    return source.replace(old, new)

for short in ("Log", "Grids", "Tiles", "ColorDialog", "Config"):
    module = "Std" + short
    source = read(repo / "Std/Mod" / (short + ".odc")).replace("\ufffc", "")
    end = "END " + module + "."
    assert source.count(end) == 1
    source = source[:source.index(end)+len(end)] + "\n"
    # The native backend cannot yet lower a dynamic string view directly
    # into a fixed-array value parameter. Materialize the canonical type
    # locally without changing the original public signatures.
    if short == "Tiles":
        source = replace(source,
            "VAR v: Views.View; w: Windows.Window; quit: BOOLEAN;",
            "VAR v: Views.View; w: Windows.Window; quit: BOOLEAN; title: Views.Title;")
        source = replace(source, "Views.OpenAux(v, Dialog.appName$);",
                         "title := Dialog.appName$; Views.OpenAux(v, title);")
        source = replace(source,
            "VAR f: Views.Frame; w: Windows.Window; file: Files.File; _res: INTEGER;",
            "VAR f: Views.Frame; w: Windows.Window; file: Files.File; _res: INTEGER; fname: Files.Name;")
        source = replace(source, "file.Register(name$, 'odc', ~Files.ask, _res);",
                         "fname := name$; file.Register(fname, 'odc', ~Files.ask, _res);")
    if short == "Config":
        source = replace(source, "StdWindows, StdDocuments;", "StdWindows, StdDocuments, StdTextConv;")
        start = source.index('\t\tConverters.Register("StdTextConv.ImportUtf8"')
        end = source.index('\t\tConverters.Register("DevBrowser.ImportSymFile"', start)
        source = source[:start] + "\t\tStdTextConv.Install;\n" + source[end:]
        source = replace(source, "screenWidth, screenHeight: INTEGER;",
                         "screenWidth, screenHeight: INTEGER; title: Views.Title;")
        source = replace(source, "Windows.dir.Open(w, doc, {Windows.isAux, Windows.neverDirty,",
                         "title := Dialog.appName$;\n\t\tWindows.dir.Open(w, doc, {Windows.isAux, Windows.neverDirty,")
        source = replace(source,
            "Windows.noVScroll, Windows.noHScroll}, Dialog.appName$, NIL,",
            "Windows.noVScroll, Windows.noHScroll}, title, NIL,")
    (out / (module + ".cp")).write_text(source, encoding="utf-8")
