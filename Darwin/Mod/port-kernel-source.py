#!/usr/bin/env python3
"""Apply the portable collector/reflective-call hooks to System/Mod64/Kernel.

Input: plain CP source exported from the 64-bit Kernel.odc, with platform
variants resolved for POSIX. Output: a separate CP port seed. Never overwrite
the original ODC. This is not a complete Darwin platform/compiler port.
"""
import argparse
import re
from pathlib import Path


def once(src, pattern, replacement):
    src, n = re.subn(pattern, lambda _: replacement, src, flags=re.M | re.S)
    if n != 1:
        raise ValueError(f"expected exactly one match ({n}): {pattern}")
    return src


def procedure(src, name, replacement, exported=False):
    star = r"\*" if exported else ""
    return once(src, rf"^\tPROCEDURE {name}{star}(?![\w*]).*?^\tEND {name};",
                replacement)


def port(src):
    src = once(src, r"\bIMPORT S := SYSTEM;",
               "IMPORT S := SYSTEM, DarwinKernel, Host := DarwinKernelLib;")
    src = once(src, r"^\t\tnofcand: INTEGER;",
               "\t\tnofcand: INTEGER;\n\t\tstackScanMin, stackScanMax: LONGINT;")
    src = once(src, r"^\tPROCEDURE \[code\] Next \(b: Block\): Block.*?(?=^\tPROCEDURE CheckCandidates;)",
               """\tPROCEDURE Next (b: Block): Block;
\tBEGIN
\t\tRETURN S.VAL(Block, DarwinKernel.NextBlock(S.VAL(S.ADDRESS, b),
\t\t\tS.VAL(S.ADDRESS, b.tag), b.last))
\tEND Next;

""")
    src = procedure(src, "MarkLocals", """\t(* Scan the native activation stack and saved nonvolatile registers.
\t   All actual object marking remains in CheckCandidates/Mark. *)
\tPROCEDURE [ccall] MarkCandidate (p: LONGINT);
\tBEGIN
\t\tIF (p > stackScanMin) & (p < stackScanMax)
\t\t\t& (~strictStackSweep OR (p MOD 16 = 0)) THEN
\t\t\tcandidates[nofcand] := p; INC(nofcand);
\t\t\tIF nofcand = LEN(candidates) - 1 THEN
\t\t\t\tCheckCandidates; nofcand := 0
\t\t\tEND
\t\tEND
\tEND MarkCandidate;

\tPROCEDURE MarkLocals;
\t\tVAR c: Cluster;
\tBEGIN
\t\tnofcand := 0; c := root;
\t\tWHILE c.next # NIL DO c := c.next END;
\t\tstackScanMin := S.VAL(LONGINT, root);
\t\tstackScanMax := S.VAL(LONGINT, c) + c.size;
\t\t(* A failed root scan must never be followed by Sweep. *)
\t\tIF Host.ScanRoots(MarkCandidate) = 0 THEN HALT(137) END;
\t\tcandidates[nofcand] := stackScanMax; INC(nofcand);
\t\tCheckCandidates
\tEND MarkLocals;""")
    src = procedure(src, "Call", """\tPROCEDURE Call* (adr: S.ADDRESS; sig: Signature; IN par: ARRAY OF S.ADDRESS; n: INTEGER): LONGINT;
\t\tVAR result: LONGINT; p: S.ADDRESS;
\tBEGIN
\t\tASSERT(sig # NIL); ASSERT((sig.num >= 0) & (sig.num <= 32));
\t\tASSERT((n >= 0) & (n <= LEN(par)));
\t\tp := 0; IF n > 0 THEN p := S.ADR(par[0]) END;
\t\tASSERT(Host.SignatureCall(adr, S.VAL(S.ADDRESS, sig), 12 + 12 * sig.num,
\t\t\tp, n, result) # 0, 20);
\t\tRETURN result
\tEND Call;""", True)
    src = procedure(src, "InitFpu", """\tPROCEDURE InitFpu;
\tBEGIN
\t\tASSERT(DarwinKernel.InitFpu())
\tEND InitFpu;""")
    # Native Try reports while the faulting CP activation stack is still live.
    src = procedure(src, "Try", """\tPROCEDURE^ HandleTrap*;

\tPROCEDURE Try* (h: TryHandler; a, b, c: S.ADDRESS);
\t\tVAR status: INTEGER;
\tBEGIN
\t\tIF ~platform.initialized THEN
\t\t\tBString('Fatal: No Platform hook installed into Kernel'); BLn; Quit(1)
\t\tELSE
\t\t\tINC(tryCount);
\t\t\tstatus := Host.TryAddress(S.VAL(S.ADDRESS, h), a, b, c, S.ADR(HandleTrap));
\t\t\tDEC(tryCount)
\t\tEND
\tEND Try;""", True)
    src = once(src, r"^\tPROCEDURE \[code\] PUSH .*?^\tPROCEDURE \[code\] RETR \(\): REAL;[^\n]*\n", "")
    src = once(src, r"^\tPROCEDURE \[code\] FINIT .*?^\tPROCEDURE \[code\] FSTCW [^\n]*\n", "")
    # Feed software trap info to the original HandleTrap, otherwise delegate
    # hardware trap information to the platform.
    src = once(src, r"VAR recursive: BOOLEAN; tpc, tsp, tfp: S.ADDRESS;",
               "VAR recursive: BOOLEAN; tpc, tsp, tfp: S.ADDRESS; nativeRecursive: INTEGER;")
    src = once(src, r"platform.GetTrapInfo\(tpc, tsp, tfp, err, val, recursive\);",
               """IF Host.TrapInfo(tpc, tsp, tfp, err, val, nativeRecursive) # 0 THEN
\t\t\t\trecursive := nativeRecursive # 0
\t\t\tELSE platform.GetTrapInfo(tpc, tsp, tfp, err, val, recursive)
\t\t\tEND;""")
    return src


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    if args.source.resolve() == args.output.resolve():
        parser.error("output must differ from source")
    result = port(args.source.read_text(encoding="utf-8"))
    with args.output.open("x", encoding="utf-8") as f:
        f.write(result)


if __name__ == "__main__":
    main()
