"""Prepare source exports of the existing Kernel and StdLoader for ARM64.

The files are integration inputs, not a complete ARM64 Kernel build:
machine-specific Kernel code and the Darwin Platform still need porting.
The original ODCs and heap/GC layouts are intentionally not changed.
"""
import pathlib
import re
import sys
from runpy import run_path

root = pathlib.Path(sys.argv[1])
kernel = (root / "Kernel.cp").read_text()
loader = (root / "Loader.cp").read_text()

def change(s, old, new, count=1):
    if s.count(old) != count:
        raise SystemExit(f"source changed: {old!r}, expected {count}, got {s.count(old)}")
    return s.replace(old, new)

# Identifier.typ is a descriptor address, not a 32-bit type code.
kernel = run_path(str(pathlib.Path(__file__).with_name("prepare-fin-identifier.py")))["prepare"](kernel)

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

# The inherited LP64 frontend still types SYSTEM.TYP as INTEGER.
# Make the address intent explicit at all recursive allocation sites.
kernel = change(kernel, "NewRec(S.TYP(FList))", "NewRec(S.VAL(S.ADDRESS, S.TYP(FList)))", 3)
kernel = change(kernel, "NewRec(S.TYP(CList))", "NewRec(S.VAL(S.ADDRESS, S.TYP(CList)))")

# Foreign entry points are addresses, not 32-bit integers.
kernel = change(kernel, "ThisDllObj* (mode, fprint: INTEGER; IN dll, name: ARRAY OF CHAR): INTEGER",
                "ThisDllObj* (mode, fprint: INTEGER; IN dll, name: ARRAY OF CHAR): S.ADDRESS", 2)
kernel = change(kernel, "ThisDllObj*: PROCEDURE (mode, fprint: INTEGER; IN dll, name: ARRAY OF CHAR): INTEGER;",
                "ThisDllObj*: PROCEDURE (mode, fprint: INTEGER; IN dll, name: ARRAY OF CHAR): S.ADDRESS;")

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

# Keep Kernel independent of foreign-library loading during bootstrap.
# A Darwin Platform implementation installs these ordinary CP callbacks
# before SetPlatform; the concrete adapter lives in Darwin/Mod.
kernel = change(kernel, "\t\t\tgradualCommit: BOOLEAN;",
    """\t\t\tNativeCall*: PROCEDURE (target, signature: S.ADDRESS; signatureBytes: INTEGER;
				values: S.ADDRESS; count: INTEGER; OUT result: LONGINT): BOOLEAN;
			NativeScan*: PROCEDURE (visit: PROCEDURE (candidate: LONGINT)): BOOLEAN;
			NativeFpu*: PROCEDURE (): BOOLEAN;
			gradualCommit: BOOLEAN;""")
kernel = change(kernel, "\t\tnofcand: INTEGER;",
                "\t\tnofcand: INTEGER;\n\t\tstackScanMin, stackScanMax: LONGINT;")

def replace_proc(src, name, body, exported=False, prefix=""):
    star = r"\*" if exported else ""
    pattern = rf"^\tPROCEDURE {prefix}{name}{star}(?![\w*]).*?^\tEND {name};"
    result, n = re.subn(pattern, lambda _: body, src, flags=re.M | re.S)
    if n != 1:
        raise SystemExit(f"Kernel procedure {name}: found {n}")
    return result

# The x86 stack-call sequence is replaced by a signature-driven platform
# call. No SP writes, no copying a foreign aggregate ABI into native CP.
kernel = replace_proc(kernel, "Call", """\tPROCEDURE Call* (adr: S.ADDRESS; sig: Signature; IN par: ARRAY OF S.ADDRESS; n: INTEGER): LONGINT;
		VAR result: LONGINT; values: S.ADDRESS;
	BEGIN
		ASSERT(platform # NIL); ASSERT(platform.NativeCall # NIL);
		ASSERT(sig # NIL); ASSERT((sig.num >= 0) & (sig.num <= 32));
		ASSERT((n >= 0) & (n <= LEN(par)) & (n <= 32));
		values := 0; IF n > 0 THEN values := S.ADR(par[0]) END;
		ASSERT(platform.NativeCall(adr, S.VAL(S.ADDRESS,sig), 12+12*sig.num, values,n,result),20);
		RETURN result
	END Call;""", True)

# Only candidate enumeration changes. The original CheckCandidates,
# Mark, MarkGlobals, MarkFinObj and Sweep stay intact. In particular a
# failed native scan is fatal rather than permitting collection.
kernel = replace_proc(kernel, "MarkLocals", """\tPROCEDURE MarkCandidate (p: LONGINT);
	BEGIN
		IF (p > stackScanMin) & (p < stackScanMax) & (~strictStackSweep OR (p MOD 16 = 0)) THEN
			candidates[nofcand] := p; INC(nofcand);
			IF nofcand = LEN(candidates)-1 THEN CheckCandidates; nofcand := 0 END
		END
	END MarkCandidate;

	PROCEDURE MarkLocals;
		VAR c: Cluster;
	BEGIN
		nofcand := 0; c := root;
		WHILE c.next # NIL DO c := c.next END;
		stackScanMin := S.VAL(LONGINT,root); stackScanMax := S.VAL(LONGINT,c)+c.size;
		ASSERT(platform.NativeScan # NIL);
		IF ~platform.NativeScan(MarkCandidate) THEN HALT(20) END;
		candidates[nofcand] := stackScanMax; INC(nofcand); CheckCandidates
	END MarkLocals;""")
kernel = replace_proc(kernel, "InitFpu", """\tPROCEDURE InitFpu;
	BEGIN ASSERT(platform # NIL); ASSERT(platform.NativeFpu # NIL);
		ASSERT(platform.NativeFpu())
	END InitFpu;""")

# COM's x86-specific 32-bit vtable/reference-count representation is not
# supported on Darwin. Preserve the exported command signatures but fail
# closed rather than pretending interface reference counting succeeded.
for name in ("AddRef", "Release", "Release2"):
    kernel = replace_proc(kernel, name,
        f"\tPROCEDURE {name}* (p: INTEGER): INTEGER;\n"
        f"\tBEGIN HALT(20); RETURN 0\n\tEND {name};", True, r"\[noframe\] ")

# Erase is ordinary CP and is retained; remove the unused x86 ALLOC and
# the COM assembly declarations. No original ODC is modified.
start = kernel.index("\tPROCEDURE [code] ALLOC")
end = kernel.index("\tPROCEDURE (VAR id: Identifier)",start)
kernel = kernel[:start] + kernel[end:]
start = kernel.index("\tPROCEDURE [code] FINIT")
end = kernel.index("\t(* procedure for memory erase *)",start)
kernel = kernel[:start] + kernel[end:]
start = kernel.index("\tPROCEDURE [code] PUSH")
end = kernel.index("\tPROCEDURE Call*",start)
kernel = kernel[:start] + kernel[end:]
# Platform is not available at the initial bootstrap entry. Darwin's
# startup FP state is reset as part of SetPlatform, before InitHeap.
start = kernel.index("\tPROCEDURE Init;")
end = kernel.index("\tEND Init;",start)
kernel = kernel[:start] + change(kernel[start:end], "\t\tInitFpu;\n", "") + kernel[end:]
kernel = change(kernel, "\t\tplatform.initialized := TRUE;",
    """\t\tASSERT(platform.NativeCall # NIL); ASSERT(platform.NativeScan # NIL);
		ASSERT(platform.NativeFpu # NIL); InitFpu;
		platform.initialized := TRUE;""")
kernel = change(kernel, "S.GETREG(ML, modList)\t(* linker loads module list to BX *)",
                "HALT(20) (* native loader must supply BootInfo or preset modList *)")
# Frame records retain the original FP chain; the return PC is four bytes
# past a native ARM64 call. Unwound hardware contexts have no live FP.
kernel = change(kernel, "fr.pc := ar.a; DEC(fr.pc);", "fr.pc := ar.a; DEC(fr.pc,4);")
kernel = change(kernel, "IF ~(defLogger IN dirty) THEN LogThisStack(pc, fp) END;",
                "IF (fp # 0) & ~(defLogger IN dirty) THEN LogThisStack(pc, fp) END;")


loader = change(loader, "i, x, fp, ofp, opt, a, di, mi, ci, vi: INTEGER;", "i, x, fp, ofp, opt: INTEGER; a, di, mi, ci, vi: S.ADDRESS;")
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
# Validate the producer's header sizes before allocation. This is not a sandbox for hostile OCF.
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
# Current direct backend permits only procedure imports, never foreign data
# or descriptors. The original loader handles library load failures and
# keeps NIL in the CP module import table for foreign libraries.
loader = change(loader, "IF x IN {mVar, mProc} THEN", "IF x = mProc THEN")
start = loader.index("\t\t\t\t\t\t\tELSIF x = mTyp THEN", loader.index("ELSE\t(* imp is dll *)"))
end = loader.index("\n\t\t\t\t\t\t\tEND\n", start)
loader = loader[:start] + "\t\t\t\t\t\t\tELSE Error(syntaxError,mod,NIL)" + loader[end:]
loader = change(loader, "\t\t\t\t\t\tRNum(x)\n\t\t\t\t\tEND;", "\t\t\t\t\t\tIF res <= done THEN RNum(x) END\n\t\t\t\t\tEND;")
# The disk reader reports EOF rather than trapping. Reject truncated object
# input and stop the existing relocation/deallocation path on read failure.
loader = change(loader, "inp.ReadByte(b); x := y + 1000000H * b",
                "inp.ReadByte(b); x := y + 1000000H * b; IF inp.eof THEN res := syntaxError END")
loader = change(loader, "WHILE b < 0 DO INC(y, ASH(b + 128, s)); INC(s, 7); inp.ReadByte(b) END;",
                """WHILE (b < 0) & ~inp.eof DO
            IF s >= 28 THEN res := syntaxError; x := 0; RETURN END;
            INC(y, ASH(b + 128, s)); INC(s, 7); inp.ReadByte(b)
        END;
        IF inp.eof OR ((s = 28) & (b > 7) & (b < 120)) THEN res := syntaxError; x := 0; RETURN END;""")
loader = change(loader, "WHILE (i < n) & (b # 0) DO",
                "WHILE (i < n) & (b # 0) & ~inp.eof DO")
loader = change(loader, "WHILE b # 0 DO inp.ReadByte(b) END;",
                "IF (b # 0) OR inp.eof THEN BadInput; name[0] := 0X; RETURN END;")
loader = change(loader, "Utf8ToString(s, name, res); ASSERT(res = 0)",
                "Utf8ToString(s, name, res); IF res # 0 THEN BadInput END")
# RName has a local res variable; report through a separate procedure.
loader = change(loader, "\tPROCEDURE RName (VAR name: ARRAY OF CHAR);",
                "\tPROCEDURE BadInput; BEGIN res := syntaxError END BadInput;\n\n\tPROCEDURE RName (VAR name: ARRAY OF CHAR);")
loader = change(loader, "IF (n = OFtag) & (p = Kernel.processor) THEN",
                "IF (res = done) & (n = OFtag) & (p = Kernel.processor) THEN")
loader = change(loader, "IF (mod.hs < 32) OR (mod.hs MOD 16 # 0) OR",
                "IF (res # done) OR (mod.hs < 32) OR (mod.hs MOD 16 # 0) OR")
loader = change(loader, "IF name = mod.name THEN", "IF (res = done) & (name = mod.name) THEN")
loader = change(loader, "WHILE n > 0 DO", "WHILE (n > 0) & (res = done) DO")
loader = change(loader, "inp.ReadBytes(cp^, 0, mod.cs);",
                "inp.ReadBytes(cp^, 0, mod.cs); IF inp.eof THEN Error(syntaxError,mod,NIL) END;")
loader = change(loader, "RNum(offset);", "RNum(offset); IF res # done THEN RETURN END;")
loader = change(loader, "RName(name); RNum(fp); opt := 0;",
                "RName(name); RNum(fp); opt := 0; IF res <= done THEN")
loader = change(loader, "IF res <= done THEN RNum(x) END",
                "END; IF res <= done THEN RNum(x) END")
loader = change(loader, "i := 0; n := LEN(name) - 1; inp.ReadByte(b);",
                "i := 0; n := MIN(LEN(name), LEN(s)) - 1; inp.ReadByte(b);")
# Retain the syntax result instead of converting a failed name read into
# fileNotFound. Only close an importing file that is still open.
loader = change(loader, "ELSE Error(fileNotFound, mod, NIL)\n\t\t\t\t\tEND",
                "ELSIF res = done THEN Error(fileNotFound, mod, NIL)\n\t\t\t\t\tEND")
loader = change(loader, "mod.link.file.Close; mod.link.file := NIL;",
                "IF mod.link.file # NIL THEN mod.link.file.Close; mod.link.file := NIL END;")
prepare_trap_stack = run_path(str(pathlib.Path(__file__).with_name("prepare-trap-stack.py")))["prepare"]
prepare_packed_debug_refs = run_path(str(pathlib.Path(__file__).with_name("prepare-packed-debug-refs.py")))["prepare"]
(root / "Kernel.cp").write_text(prepare_trap_stack(kernel))
(root / "Loader.cp").write_text(prepare_packed_debug_refs(loader))
