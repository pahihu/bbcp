"""Prepare source exports of the existing Kernel and StdLoader for ARM64.

The files are integration inputs, not a complete ARM64 Kernel build:
machine-specific Kernel code and the Darwin Platform still need porting.
The original ODCs and heap/GC layouts are intentionally not changed.
"""
import pathlib
import re
import sys

root = pathlib.Path(sys.argv[1])
kernel = (root / "Kernel.cp").read_text()
loader = (root / "Loader.cp").read_text()

def change(s, old, new, count=1):
    if s.count(old) != count:
        raise SystemExit(f"source changed: {old!r}, expected {count}, got {s.count(old)}")
    return s.replace(old, new)

# Existing AMD64 module-memory API truncates addresses to INTEGER.
kernel = change(kernel, "processor* = 12;\t(* amd64 *)", "processor* = 13;\t(* native ARM64 OCF *)")
kernel = change(kernel, "VAR descAdr, metaAdr, codeAdr, varAdr: INTEGER)", "VAR descAdr, metaAdr, codeAdr, varAdr: S.ADDRESS)")
kernel = change(kernel, "Adr := SHORT(base)", "Adr := base", 4)
kernel = change(kernel, "metaSize, codeSize, metaAdr, codeAdr: INTEGER)", "metaSize, codeSize: INTEGER; metaAdr, codeAdr: S.ADDRESS)")
kernel = change(kernel, "descAdr, metaAdr, codeAdr, varAdr: INTEGER);", "descAdr, metaAdr, codeAdr, varAdr: S.ADDRESS);")
# NewArr's first parameter is either a small builtin element code or a
# descriptor address.  The old AMD64 implementation limits it to int32.
kernel = change(kernel, "NewArr* (eltyp, nofelem, nofdim: INTEGER)", "NewArr* (eltyp: S.ADDRESS; nofelem, nofdim: INTEGER)", 2)
kernel, n = re.subn(r"eltyp := SHORT\(S\.ADR\((\w+Type)\)\)", r"eltyp := S.ADR(\1)", kernel)
assert n == 14, n
# CASE is restricted to INTEGER by this frontend. Only narrow the
# explicitly enumerated builtin-tag range; descriptor addresses stay wide.
kernel = change(kernel, "CASE eltyp OF", "IF (eltyp >= -1) & (eltyp <= 12) THEN CASE SHORT(eltyp) OF")
kernel = change(kernel, "ELSE\t(* eltyp is desc *)", "END ELSE\t(* eltyp is desc *)")

# Replace only the AMD64 instruction body of the original block walker.
# The same rounded stride is used for records, arrays and free blocks.
# Keep all address arithmetic wide, including descriptor addresses >4 GB.
start = kernel.index("\tPROCEDURE [code] Next (b: Block): Block")
end = kernel.index("\n\tPROCEDURE CheckCandidates;", start)
kernel = kernel[:start] + """\tPROCEDURE Next (b: Block): Block;
		VAR tag, stride: LONGINT; size: INTEGER;
	BEGIN
		tag := S.VAL(LONGINT, b.tag);
		S.GET(tag DIV 4 * 4, size);
		ASSERT(size >= 0); stride := LONG(size);
		IF ODD(tag DIV 2) THEN INC(stride, b.last - S.ADR(b.last)) END;
		ASSERT(stride >= 0);
		stride := (stride + 23) DIV 16 * 16;
		IF stride < 32 THEN stride := 32 END;
		RETURN S.VAL(Block, S.VAL(LONGINT, b) + stride)
	END Next;
""" + kernel[end:]


loader = change(loader, "i, x, fp, ofp, opt, a, di, mi, ci, vi: INTEGER;", "i, x, fp, ofp, opt, a: INTEGER; di, mi, ci, vi: S.ADDRESS;")
loader = change(loader, "SHORT(mod.mad), SHORT(mod.cad)", "mod.mad, mod.cad", 2)
loader = change(loader, "SHORT(mod.dad),", "mod.dad,")
loader = change(loader, "SHORT(mod.vad)", "mod.vad")
# Restrict the native loader to the fixup kinds emitted by the native writer.
# Never interpret ARM64 code bytes using x86-relative fixups.
start = loader.index("\t\t\t\tELSIF t = relative THEN")
end = loader.index("\n\t\t\t\tELSE Error(syntaxError", start)
loader = loader[:start] + """				ELSIF t = copy THEN
					sr := S.VAL(AdrRef, adr + offset);
					ar := S.VAL(AdrRef, linkadr); ar.a := sr.a""" + loader[end:]
loader = change(loader, "t, n, x, immLen: INTEGER; linkadr: LONGINT;", "t, n, x, off, limit, steps: INTEGER; linkadr: LONGINT;")
# Bound every eight-byte write, require the original sentinel and reject
# nonaligned code literals. Metadata slots can be 4-byte aligned.
start = loader.index("\t\t\t\tIF link > 0 THEN linkadr")
end = loader.index("\n\t\t\t\tir := S.VAL(IntRef, linkadr);", start)
loader = loader[:start] + """				INC(steps);
				IF (steps > 1000000) OR (link = MIN(INTEGER)) THEN Error(syntaxError,mod,NIL); RETURN END;
				IF link > 0 THEN
					off := link; limit := mod.cs; linkadr := mod.cad + link;
					IF off MOD 8 # 0 THEN Error(syntaxError,mod,NIL); RETURN END
				ELSE alink := -link;
					IF alink < mod.ms THEN off := alink; limit := mod.ms; linkadr := mod.mad + off
					ELSE off := alink - mod.ms; limit := mod.ds; linkadr := mod.dad + off
					END
				END;
				IF (off < 0) OR (off > limit-8) OR (off MOD 4 # 0) THEN Error(syntaxError,mod,NIL); RETURN END;
				ir := S.VAL(IntRef,linkadr+4);
				IF ir.i # 11223344H THEN Error(syntaxError,mod,NIL); RETURN END;""" + loader[end:]
loader = change(loader, "RNum(link);\n\t\tWHILE link # 0 DO", "steps := 0; RNum(link);\n\t\tWHILE (link # 0) & (res = done) DO")
loader = change(loader, "ELSE Error(syntaxError, mod, NIL); n := 0", "ELSE Error(syntaxError, mod, NIL); RETURN")
# If a malformed group fails, subsequent Fixup calls do not use the file
# cursor or write any memory; the original error path deallocates the module.
loader = change(loader, "steps := 0; RNum(link);", "IF res # done THEN RETURN END; steps := 0; RNum(link);")
# Validate the producer's header sizes before allocation and reject the
# unsupported foreign-library path. This is not a sandbox for hostile OCF.
loader = change(loader, "RWord(mod.cs); RWord(mod.vs);", """RWord(mod.cs); RWord(mod.vs);
					IF (mod.hs < 32) OR (mod.hs MOD 16 # 0) OR
						(mod.ms < 1) OR (mod.ds < 160) OR (mod.cs < 4) OR
						(mod.cs MOD 4 # 0) OR (mod.cs >= 800000H) OR
						(LONG(mod.ms)+mod.ds >= 800000H) OR (mod.vs < 0) OR
						(mod.vs >= 1000000H) OR
						(LONG(mod.hs)+mod.ms+mod.ds+mod.cs+6 > mod.file.Length()) THEN
						Error(syntaxError,mod,NIL); RETURN
					END;""")
loader = change(loader, "RNum(n); RName(name);", "RNum(n); IF (n < 0) OR (n > 127) THEN Error(syntaxError,mod,NIL); RETURN END; RName(name);")
loader = change(loader, "NEW(imp); RName(imp.name);", "NEW(imp); RName(imp.name); IF imp.name[0] = '$' THEN Error(syntaxError,mod,NIL); RETURN END;")
(root / "Kernel.cp").write_text(kernel)
(root / "Loader.cp").write_text(loader)
