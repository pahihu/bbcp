#!/usr/bin/env python3
"""Export the original shared window framework without modifying ODCs."""
from pathlib import Path
from runpy import run_path
import sys

read = run_path(str(Path(__file__).with_name("export-foundation.py")))["read"]
repo = Path(__file__).resolve().parents[2]
out = Path(sys.argv[1])
out.mkdir(parents=True, exist_ok=True)
for subsystem, module in (
    ("System", "Windows"), ("Std", "Scrollbars"), ("Std", "Documents"),
    ("Std", "Registry"), ("Std", "CFrames"), ("Std", "Windows"),
):
    name = module if subsystem == "System" else subsystem + module
    source = read(repo / subsystem / "Mod" / (module + ".odc"))
    if name == "StdDocuments":
        # Four decorative embedded views surrounding existing statements.
        header, body = source.split("**)", 1)
        assert body.count("\ufffc") == 4
        source = header + "**)" + body.replace("\ufffc", "")
    if name == "StdWindows":
        # The original document has notes after the module's terminating dot.
        end = "END StdWindows."
        assert source.count(end) == 1
        source = source[:source.index(end) + len(end)] + "\n"
        header, body = source.split("**)", 1)
        assert body.count("\ufffc") == 10
        source = header + "**)" + body.replace("\ufffc", "")
        # Window dimensions are pixels; document scrollbar thickness is in UCs.
        for size, old_bar, bar in (("wid", "H", "V"), ("hei", "V", "H")):
            old = (f"IF ~(Windows.no{old_bar}Scroll IN flags) THEN\n"
                   f"\t\t\t\tINC({size}, StdDocuments.param.sbThickness)")
            new = (f"IF ~(Windows.no{bar}Scroll IN flags) THEN\n"
                   f"\t\t\t\tINC({size}, StdDocuments.param.sbThickness DIV u)")
            assert source.count(old) == 1, old
            source = source.replace(old, new)
        # Runtime concatenation is not yet lowered by the ARM64 backend.
        # Use exactly sized GC-owned strings; assignment to Title retains
        # the ordinary checked destination capacity.
        helper = """	PROCEDURE JoinTitle (IN a, b, c: ARRAY OF CHAR): JoinedTitle;
            VAR p: JoinedTitle; i: INTEGER;
            PROCEDURE Copy (IN s: ARRAY OF CHAR);
                VAR j: INTEGER;
            BEGIN
                j := 0; WHILE s[j] # 0X DO p[i] := s[j]; INC(i); INC(j) END
            END Copy;
        BEGIN
            NEW(p, LEN(a$) + LEN(b$) + LEN(c$) + 1); i := 0;
            Copy(a); Copy(b); Copy(c); p[i] := 0X; RETURN p
        END JoinTitle;

"""
        source = source.replace("\tTYPE", "\tTYPE JoinedTitle = POINTER TO ARRAY OF CHAR;\n", 1)
        source = source.replace("\tPROCEDURE GenPathTitle", helper + "\tPROCEDURE GenPathTitle", 1)
        for left, right in (("(", ")"), ("{", "}"), ("[", "]")):
            old = f'"{left}" + s2$ + "{right}"'
            assert source.count(old) == 1
            source = source.replace(old, f'JoinTitle("{left}", s2, "{right}")^$')
        old = "VAR mark2, mark1: ARRAY 16 OF CHAR;"
        assert source.count(old) == 1
        source = source.replace(old, old + " title: Views.Title;")
        old = "w.backend.SetTitle(mark1$ + w.title + mark2$)"
        assert source.count(old) == 1
        source = source.replace(old, "title := JoinTitle(mark1, w.title, mark2)^$; w.backend.SetTitle(title)")
    (out / (name + ".cp")).write_text(source, encoding="utf-8")
