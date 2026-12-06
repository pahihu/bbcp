#!/usr/bin/env python3
"""Export the original GTK2/Cairo printer directory for native LP64."""
from pathlib import Path
from runpy import run_path
import sys
read = run_path(str(Path(__file__).with_name("export-foundation.py")))["read"]
repo = Path(__file__).resolve().parents[2]
out = Path(sys.argv[1])
s = read(repo / "Lin/Mod/Gtk2Print.odc").replace("\ufffc", "")
s = s.replace('["libgtk-x11-2.0.so.0"]', '["gtk2"]')
# All declarations in this interface are fixed-prototype.
s = s.replace("[ccall16]", "[ccall]")
(out / "LinGtk2Print.cp").write_text(s, encoding="utf-8")
s = read(repo / "Lin/Mod/Printers.odc").replace("\ufffc", "")
def replace(old, new):
    global s
    assert s.count(old) == 1, old
    s = s.replace(old, new)
replace("Libc := LinLibc", "Libc := DarwinConsoleNative")
replace("Libc.close(descriptor)", "Libc.CloseFd(descriptor)")
# Copy the UTF8 suffix explicitly rather than lowering a dynamic
# concatenation of SHORTCHAR arrays.
replace('IF direct THEN path := outputPath$+"-XXXXXX"', '''IF direct THEN
            path := outputPath;
            AppendSuffix(path)''')
replace("\tPROCEDURE (p: Printer) OpenJob", '''    PROCEDURE AppendSuffix(VAR dst: ARRAY OF SHORTCHAR);
        VAR i,j: INTEGER; suffix: ARRAY 8 OF SHORTCHAR;
    BEGIN
        suffix := "-XXXXXX"; i := LEN(dst$); j := 0;
        ASSERT(i+LEN(suffix$)<LEN(dst));
        WHILE suffix[j]#0X DO dst[i]:=suffix[j]; INC(i); INC(j) END;
        dst[i]:=0X
    END AppendSuffix;

\tPROCEDURE (p: Printer) OpenJob''')
# Borrow the native C string only long enough to copy into a CP array.
replace("VAR result: INTEGER;\n\tBEGIN\n\t\tname", "VAR result, i: INTEGER; raw: GLib.PString; buf: ARRAY 512 OF SHORTCHAR;\n\tBEGIN\n\t\tname")
replace("IF printer # 0 THEN Utf.Utf8ToString(GP.gtk_printer_get_name(printer)^$, name, result) END", '''IF printer # 0 THEN
            raw:=GP.gtk_printer_get_name(printer); i:=0;
            IF raw#NIL THEN
                WHILE (i<LEN(buf)-1)&(raw[i]#0X) DO buf[i]:=raw[i]; INC(i) END;
                IF raw[i]=0X THEN buf[i]:=0X; Utf.Utf8ToString(buf,name,result) END
            END
        END''')
(out / "LinPrinters.cp").write_text(s, encoding="utf-8")
