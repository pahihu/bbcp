"""Derive the ARM64 writer from the repository's original DevCPE text.

This is a bootstrap source transformation; no alternate descriptor layout.
Keep target-specific unwind emission separate from the shared LP64 layout.
"""
import pathlib
import sys

s = pathlib.Path(sys.argv[1]).read_text()
def replace(old, new, count=1):
    global s
    if s.count(old) != count:
        raise SystemExit(f"DevCPE source changed: {old!r}, found {s.count(old)}, expected {count}")
    s = s.replace(old, new)

replace("MODULE DevCPE;", "MODULE DevCPEarm64;")
replace("END DevCPE.", "END DevCPEarm64.")
# Explicitly isolate architecture-specific unwind emission before changing
# the LP64 layout predicates. Fail if the upstream writer gains new sites.
replace("IF processor = 12 THEN DevCPUnwind.Write END;", "IF processor = 12 THEN DevCPUnwind.Write END; (* native x86 unwind only *)")
replace("processor = 12", "wide", 17)
replace("processor # 12", "~wide", 1)
replace("IF wide THEN DevCPUnwind.Write END;", "IF processor = 12 THEN DevCPUnwind.Write END;")
replace("processor: INTEGER;", "processor: INTEGER;\n\t\twide: BOOLEAN;")
replace("processor := proc;", "processor := proc; wide := (proc = 12) OR (proc = 13);")
# The ARM64 code buffer consists only of full words; no x86 NOP padding.
replace("WHILE pc MOD 4 # 0 DO DevCPM.ObjW(90X); INC(pc) END;", "IF processor = 13 THEN ASSERT(pc MOD 4 = 0) ELSE\n\t\t\tWHILE pc MOD 4 # 0 DO DevCPM.ObjW(90X); INC(pc) END\n\t\tEND;")
# Code references carry exactly the same absolute fixup link as metadata,
# with a positive code offset. No ADRP/branch-distance assumptions.
replace("\tPROCEDURE FindPtrs", """\tPROCEDURE CodeReference* (obj: DevCPT.Object; offs, site: INTEGER);
		VAR link: DevCPT.LinkList;
	BEGIN
		ASSERT((processor = 13) & (site > 0) & (site MOD 8 = 0) & (site <= pc-8));
		link := OffsetLink(obj, offs); ASSERT(link # NIL);
		PutWord(site, absolute * 1000000H + link.linkadr MOD 1000000H);
		PutWord(site+4, 11223344H); link.linkadr := site
	END CodeReference;

	PROCEDURE FindPtrs""")
pathlib.Path(sys.argv[2]).write_text(s)
