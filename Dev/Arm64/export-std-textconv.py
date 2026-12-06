#!/usr/bin/env python3
"""Prepare original StdTextConv from its ODC, including native UTF-8 checks."""
from pathlib import Path
from runpy import run_path
import sys

read = run_path(str(Path(__file__).with_name("export-foundation.py")))["read"]
repo = Path(__file__).resolve().parents[2]
out = Path(sys.argv[1])
s = read(repo / "Std/Mod/TextConv.odc", allow_trailing_nul=True).replace("\ufffc", "")
assert s.rstrip().endswith("END StdTextConv.")
s = s.replace("Files, Stores, Views, Properties,", "Files, Stores, Views, Properties, Converters,", 1)
# Unused private memory reader is 32-bit-specific and never constructed.
a = s.index("\tTYPE\n\t\tMemReader")
b = s.index("\tVAR", a)
s = s[:a]+s[b:]
a = s.index("\t(* MemReader *)")
b = s.index("\tPROCEDURE WriteWndChar", a)
s = s[:a]+s[b:]
# Preserve the original private CP1252/CP850 tables, BOM policy, line
# normalization, UTF-8 fallback and supplementary-character replacement.
# Validate all continuation bytes and reject overlong or surrogate encodings.
a = s.index("\t\tPROCEDURE ReadUtf8Char")
b = s.index("\n\tBEGIN\n\t\tASSERT(f # NIL, 20);", a)
s = s[:a]+"""        PROCEDURE ReadUtf8Char (VAR rd: Files.Reader; VAR ch: CHAR);
            VAR b: BYTE; lead, c, n, value, min, i: INTEGER;
        BEGIN
            rd.ReadByte(b); ch := 0X;
            IF rd.eof THEN RETURN END;
            lead := b MOD 256;
            IF lead < 128 THEN ch := CHR(lead); RETURN
            ELSIF (lead >= 194) & (lead <= 223) THEN n := 1; value := lead MOD 32; min := 128
            ELSIF (lead >= 224) & (lead <= 239) THEN n := 2; value := lead MOD 16; min := 2048
            ELSIF (lead >= 240) & (lead <= 244) THEN n := 3; value := lead MOD 8; min := 65536
            ELSE n := 0; value := 0; min := 1; formatError := TRUE
            END;
            i := 0;
            WHILE (i < n) & ~formatError DO
                rd.ReadByte(b); c := b MOD 256;
                IF rd.eof OR (c < 128) OR (c > 191) THEN formatError := TRUE
                ELSE value := 64*value + c MOD 64
                END;
                INC(i)
            END;
            IF (value < min) OR (value > 10FFFFH) OR ((value >= 0D800H) & (value <= 0DFFFH)) THEN
                formatError := TRUE
            END;
            IF formatError THEN rd.SetPos(rd.Base().Length()); rd.eof := TRUE
            ELSIF value > 0FFFFH THEN ch := "?"
            ELSE ch := CHR(value)
            END
        END ReadUtf8Char;
""" + s[b:]
# A trailing unpaired UTF-16 byte is not a character. Do not read beyond
# the file or invent a zero high byte.
assert s.count("WHILE len > 0 DO") == 1
s = s.replace("WHILE len > 0 DO", "WHILE len >= 2 DO")
# Materialize the digit-space literal as a wide string for the native formatter.
s=s.replace('w.WriteSString("]\x8f\x8f\x8f")','w.WriteString("]\x8f\x8f\x8f")')
# One registration phase shared by original StdConfig and the headless
# reflective dispatch regression. The .cp association is native UTF-8.
s = s.replace("END StdTextConv.", """    PROCEDURE Install*;
    BEGIN
        Converters.Register("StdTextConv.ImportUtf8", "StdTextConv.ExportUtf8", "TextViews.View", "utf8", {Converters.importAll});
        Converters.Register("StdTextConv.ImportUtf8", "StdTextConv.ExportUtf8", "TextViews.View", "cp", {});
        Converters.Register("StdTextConv.ImportText", "StdTextConv.ExportText", "TextViews.View", "txt", {});
        Converters.Register("StdTextConv.ImportUnicode", "StdTextConv.ExportUnicode", "TextViews.View", "utf", {});
        Converters.Register("StdTextConv.ImportDosText", "", "TextViews.View", "txt", {});
        Converters.Register("StdTextConv.ImportHex", "", "TextViews.View", "dat", {Converters.importAll});
        Converters.Register("StdTextConv.ImportUtf8", "StdTextConv.ExportUtf8", "TextViews.View", "xml", {});
        Converters.Register("StdTextConv.ImportUtf8", "StdTextConv.ExportUtf8", "TextViews.View", "html", {})
    END Install;

END StdTextConv.""")
(out / "StdTextConv.cp").write_text(s,encoding="utf-8")
