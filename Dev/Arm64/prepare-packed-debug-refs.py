"""Allow the canonical packed descriptor slots in a native StdLoader export."""

from pathlib import Path
import sys


def prepare(source):
    marker = "\tPROCEDURE SupportsPackedDebugRefs*"
    if marker in source:
        return source

    def replace(old, new):
        nonlocal source
        if source.count(old) != 1:
            raise ValueError(f"StdLoader packed reference anchor changed: {old!r}")
        source = source.replace(old, new)

    replace("\tPROCEDURE Fixup (", """\t(* The compiler can also run with an older loader from a bootstrap image. *)
\tPROCEDURE SupportsPackedDebugRefs* (): BOOLEAN;
\tBEGIN
\t\tRETURN TRUE
\tEND SupportsPackedDebugRefs;

\tPROCEDURE PackedDescriptorSlot (base: S.ADDRESS; size, slot: INTEGER): BOOLEAN;
\t\tVAR pos: INTEGER; tag, form, ch: SHORTCHAR;

\t\tPROCEDURE Read (OUT byte: SHORTCHAR): BOOLEAN;
\t\tBEGIN
\t\t\tIF pos >= size THEN RETURN FALSE END;
\t\t\tS.GET(base + pos, byte); INC(pos); RETURN TRUE
\t\tEND Read;

\tBEGIN
\t\tIF (slot < 2) OR (slot > size - 8) THEN RETURN FALSE END;
\t\tpos := 0;
\t\tWHILE pos < slot DO
\t\t\tIF ~Read(tag) OR (tag = 0X) THEN RETURN FALSE END;
\t\t\tIF tag >= 0FDX THEN
\t\t\t\tIF ~Read(form) THEN RETURN FALSE END;
\t\t\t\tIF form = 10X THEN
\t\t\t\t\tIF pos = slot THEN RETURN TRUE END;
\t\t\t\t\tINC(pos, 8)
\t\t\t\tEND
\t\t\tEND;
\t\t\t(* Each entry has a signed number. Procedure and variable entries also have a name. *)
\t\t\tREPEAT IF ~Read(ch) THEN RETURN FALSE END UNTIL ch < 80X;
\t\t\tIF tag >= 0FCX THEN
\t\t\t\tREPEAT IF ~Read(ch) THEN RETURN FALSE END UNTIL ch = 0X
\t\t\tEND
\t\tEND;
\t\tRETURN FALSE
\tEND PackedDescriptorSlot;

\tPROCEDURE Fixup (""")
    replace("(off < 0) OR (off > limit-8) OR (off MOD 4 # 0)", "(off < 0) OR (off > limit-8)")
    replace("\t\t\t\tir := S.VAL(IntRef,linkadr+4);", """\t\t\t\tIF (off MOD 4 # 0) & ((link > 0) OR (-link >= mod.ms) OR
\t\t\t\t\t(mod.mod.rsize < 1) OR (mod.mod.rsize > mod.ms) OR
\t\t\t\t\t~PackedDescriptorSlot(mod.mad, mod.mod.rsize, off)) THEN
\t\t\t\t\tError(syntaxError,mod,NIL); RETURN
\t\t\t\tEND;
\t\t\t\tir := S.VAL(IntRef,linkadr+4);""")
    replace("ELSIF t = copy THEN", "ELSIF (t = copy) & (off MOD 4 = 0) THEN")
    return source


if __name__ == "__main__":
    path = Path(sys.argv[1])
    path.write_text(prepare(path.read_text()))
