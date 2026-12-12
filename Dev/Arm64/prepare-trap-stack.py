"""Add the ARM64 snapshot reader to an already prepared Kernel export."""

from pathlib import Path
import sys


def prepare_snapshot(source):
    def replace(old, new, count=1):
        nonlocal source
        if source.count(old) != count:
            raise ValueError(f"Kernel trap-stack anchor changed: {old!r}")
        source = source.replace(old, new)

    if "\tPROCEDURE InstallTrapFrames* " in source:
        return source

    replace("\t\ttrapViewer, trapChecker: Handler;", """\t\ttrapViewer, trapChecker: Handler;
\t\tnativeTrapFrame: PROCEDURE (index: INTEGER; OUT pc, fp: S.ADDRESS): INTEGER;""")
    replace("\tPROCEDURE InstallTrapViewer*", """\tPROCEDURE InstallTrapFrames* (read: PROCEDURE (index: INTEGER; OUT pc, fp: S.ADDRESS): INTEGER);
\tBEGIN
\t\tnativeTrapFrame := read
\tEND InstallTrapFrames;

\tPROCEDURE InstallTrapViewer*""")
    # Syscalls and stack-pointer validation apply only to live frames.
    replace("GetRefFrameDo (VAR fr: FrameDesc)", "GetRefFrameDo (VAR fr: FrameDesc; saved: BOOLEAN)")
    replace("fr.eos := fr.eos OR ~platform.InActivationStack(fr.fp);",
            "fr.eos := fr.eos OR (~saved & ~platform.InActivationStack(fr.fp));")
    replace("m := modList; fr.modpc := fr.pc;",
            "m := modList; fr.modpc := fr.pc; fr.p := ''; fr.pos := undefined;")
    replace("GetRefFrameDo(fr)", "GetRefFrameDo(fr, FALSE)", 2)

    # Reuse the canonical name/source-position lookup for captured PCs.
    # The saved FP is formatted as an address and is never dereferenced.
    start = source.index("\tPROCEDURE LogThisStack ")
    end = source.index("\tEND LogThisStack;", start)
    old = source[start:end]
    print_start = old.index("\t\t\tBInt(frame.depth)")
    print_end = old.index("\t\t\tGetRefFrame(frame)", print_start)
    print_frame = old[print_start:print_end]
    replace(old, """\tPROCEDURE LogThisStack (pc, fp: S.ADDRESS);
\t\tVAR frame: FrameDesc; u, index, status: INTEGER; saved: BOOLEAN;
\tBEGIN
\t\tu := unit; unit := defLogger;
\t\tindex := 0; status := 0; saved := fp = 0;
\t\tIF saved THEN
\t\t\tIF nativeTrapFrame # NIL THEN
\t\t\t\tstatus := nativeTrapFrame(index, frame.pc, frame.fp)
\t\t\tEND
\t\tELSE
\t\t\tGetThisRefFrame(frame, pc, fp);
\t\t\tIF ~frame.eos THEN status := 1 END
\t\tEND;
\t\tWHILE (status = 1) & (index < 256) DO
\t\t\tIF saved THEN
\t\t\t\tframe.eos := FALSE; frame.depth := index - 1;
\t\t\t\tGetRefFrameDo(frame, TRUE)
\t\t\tEND;
""" + print_frame + """\t\t\tINC(index);
\t\t\tIF saved THEN status := nativeTrapFrame(index, frame.pc, frame.fp)
\t\t\tELSE
\t\t\t\tGetRefFrame(frame);
\t\t\t\tIF frame.eos THEN status := 0 END
\t\t\tEND
\t\tEND;
\t\tIF (status = 1) OR (status = -2) THEN
\t\t\tBString("... stack walk truncated"); BLn
\t\tEND;
\t\tunit := u
""")
    replace("IF (fp # 0) & ~(defLogger IN dirty) THEN LogThisStack(pc, fp) END;",
            "IF ~(defLogger IN dirty) THEN LogThisStack(pc, fp) END;")
    return source


def prepare_frame_reader(source):
    source = prepare_snapshot(source)
    if "\tPROCEDURE GetTrapFrame* " in source:
        return source

    anchor = "\tEND GetRefFrameDo;"
    if source.count(anchor) != 1:
        raise ValueError(f"Kernel trap-frame reader anchor changed: {anchor!r}")
    return source.replace(anchor, anchor + """

\t(** Read a captured hardware trap frame during trap reporting.
\t    1: frame, 0: end, -1: snapshot unavailable or invalid index,
\t    -2: capture stopped before the end of the stack. *)
\tPROCEDURE GetTrapFrame* (index: INTEGER; OUT modName, procName: Name; OUT pos: INTEGER): INTEGER;
\t\tVAR frame: FrameDesc; status: INTEGER;
\tBEGIN
\t\tmodName := ''; procName := ''; pos := undefined;
\t\tIF (index < 0) OR (nativeTrapFrame = NIL) THEN RETURN -1 END;
\t\tstatus := nativeTrapFrame(index, frame.pc, frame.fp);
\t\tIF status = 1 THEN
\t\t\tframe.eos := FALSE; frame.depth := index - 1;
\t\t\tGetRefFrameDo(frame, TRUE);
\t\t\tmodName := frame.m; procName := frame.p; pos := frame.pos
\t\tEND;
\t\tRETURN status
\tEND GetTrapFrame;""")


def prepare_value_reader(source):
    source = prepare_frame_reader(source)
    if "\tPROCEDURE GetTrapLocal* " in source:
        return source

    def add_after(anchor, code):
        nonlocal source
        if source.count(anchor) != 1:
            raise ValueError(f"Kernel trap-value reader anchor changed: {anchor!r}")
        source = source.replace(anchor, anchor + code)

    add_after(
        "nativeTrapFrame: PROCEDURE (index: INTEGER; OUT pc, fp: S.ADDRESS): INTEGER;",
        "\n\t\tnativeTrapValue: PROCEDURE (index, offset, width: INTEGER; OUT value: LONGINT): INTEGER;",
    )
    add_after("\tEND InstallTrapFrames;", """

\tPROCEDURE InstallTrapValues* (read: PROCEDURE (index, offset, width: INTEGER; OUT value: LONGINT): INTEGER);
\tBEGIN
\t\tnativeTrapValue := read
\tEND InstallTrapValues;""")
    add_after("\tEND GetTrapFrame;", """

\t(** Enumerate the scalar OCF references of a captured hardware trap frame.
\t    1: stored value bits, -1: named scalar without a captured value, 0: end.
\t    Indirect VAR slots expose the name only. The address is never followed. *)
\tPROCEDURE GetTrapLocal* (index, ordinal: INTEGER; OUT name: Utf8Name;
\t                         OUT form: SHORTCHAR; OUT value: LONGINT): INTEGER;
\t\tVAR m: Module; pc, fp, ref: S.ADDRESS; proc: Utf8Name;
\t\t\tstart, limit, offset, codePos, seen, width: INTEGER; mode: SHORTCHAR;
\tBEGIN
\t\tname := ''; form := 0X; value := 0;
\t\tIF (index < 0) OR (ordinal < 0) OR (nativeTrapFrame = NIL) THEN RETURN 0 END;
\t\tIF nativeTrapFrame(index, pc, fp) # 1 THEN RETURN 0 END;
\t\tm := modList;
\t\tWHILE (m # NIL) & ((pc < m.code) OR (pc >= m.code + m.csize)) DO m := m.next END;
\t\tIF (m = NIL) OR (m.refcnt < 0) OR (m.refs = 0) THEN RETURN 0 END;
\t\tcodePos := SHORT(pc - m.code); ref := m.refs; limit := 0;
\t\tREPEAT start := limit; GetRefProc(ref, limit, proc) UNTIL (limit = 0) OR (codePos < limit);
\t\tIF limit = 0 THEN RETURN 0 END;
\t\tseen := 0; S.GET(ref, mode);
\t\tWHILE mode >= 0FDX DO
\t\t\tINC(ref); RefCh(ref, form);
\t\t\tIF form = 10X THEN INC(ref, 8) END;
\t\t\tRefNum(ref, offset); RefName(ref, name);
\t\t\tIF form <= 0AX THEN
\t\t\t\tIF seen = ordinal THEN
\t\t\t\t\tIF (mode # 0FDX) OR (nativeTrapValue = NIL) THEN RETURN -1 END;
\t\t\t\t\t(* Parameter homes and FP are established before the first source reference. *)
\t\t\t\t\tIF SourcePos(m, codePos) = SourcePos(m, start) THEN RETURN -1 END;
\t\t\t\t\tCASE form OF
\t\t\t\t\t| 0X, 1X, 2X, 4X: width := 1
\t\t\t\t\t| 3X, 5X: width := 2
\t\t\t\t\t| 6X, 7X, 9X: width := 4
\t\t\t\t\tELSE width := 8
\t\t\t\t\tEND;
\t\t\t\t\tIF nativeTrapValue(index, offset, width, value) # 0 THEN RETURN 1 END;
\t\t\t\t\tRETURN -1
\t\t\t\tEND;
\t\t\t\tINC(seen)
\t\t\tEND;
\t\t\tS.GET(ref, mode)
\t\tEND;
\t\tname := ''; form := 0X;
\t\tRETURN 0
\tEND GetTrapLocal;""")
    return source


def prepare_indirect_reader(source):
    source = prepare_value_reader(source)
    if "\tPROCEDURE InstallTrapIndirect* " in source:
        return source

    def replace(old, new):
        nonlocal source
        if source.count(old) != 1:
            raise ValueError(f"Kernel indirect trap-value reader anchor changed: {old!r}")
        source = source.replace(old, new)

    declaration = "nativeTrapValue: PROCEDURE (index, offset, width: INTEGER; OUT value: LONGINT): INTEGER;"
    replace(declaration, declaration + """
\t\tnativeTrapIndirect: PROCEDURE (index, offset, width: INTEGER; OUT value: LONGINT): INTEGER;""")
    replace("\tEND InstallTrapValues;", """\tEND InstallTrapValues;

\tPROCEDURE InstallTrapIndirect* (read: PROCEDURE (index, offset, width: INTEGER; OUT value: LONGINT): INTEGER);
\tBEGIN
\t\tnativeTrapIndirect := read
\tEND InstallTrapIndirect;""")
    replace("Indirect VAR slots expose the name only. The address is never followed.",
            "Indirect VAR values are available when the target is in a captured frame.")
    replace("\t\t\t\t\tIF (mode # 0FDX) OR (nativeTrapValue = NIL) THEN RETURN -1 END;\n", "")
    replace("\t\t\t\t\tIF nativeTrapValue(index, offset, width, value) # 0 THEN RETURN 1 END;", """
\t\t\t\t\tIF (mode = 0FDX) & (nativeTrapValue # NIL) THEN
\t\t\t\t\t\tIF nativeTrapValue(index, offset, width, value) # 0 THEN RETURN 1 END
\t\t\t\t\tELSIF (mode = 0FFX) & (nativeTrapIndirect # NIL) THEN
\t\t\t\t\t\tIF nativeTrapIndirect(index, offset, width, value) # 0 THEN RETURN 1 END
\t\t\t\t\tEND;""".lstrip("\n"))
    return source


def prepare_address_reader(source):
    source = prepare_indirect_reader(source)
    heading = "Enumerate scalar and address OCF references of a captured hardware trap frame."
    if heading in source:
        return source

    def replace(old, new):
        nonlocal source
        if source.count(old) != 1:
            raise ValueError(f"Kernel address trap-value reader anchor changed: {old!r}")
        source = source.replace(old, new)

    replace("Enumerate the scalar OCF references of a captured hardware trap frame.", heading)
    replace("1: stored value bits, -1: named scalar without a captured value, 0: end.",
            "1: stored value bits, -1: named local without a captured value, 0: end.")
    replace("IF form <= 0AX THEN",
            "IF (form <= 0AX) OR (ORD(form) IN {12..14}) OR (form = 20X) OR (form = 22X) THEN")
    replace("| 6X, 7X, 9X: width := 4", "| 6X, 7X, 9X, 22X: width := 4")
    return source


def prepare(source):
    source = prepare_address_reader(source)
    marker = "(* Read the full LP64 descriptor address and its id. *)"
    if marker in source:
        return source

    def replace(old, new):
        nonlocal source
        if source.count(old) != 1:
            raise ValueError(f"Kernel packed reference anchor changed: {old!r}")
        source = source.replace(old, new)

    replace("p: INTEGER; (* address *)", "p: S.ADDRESS; (* address *)")
    replace("""\t\t\t\tIF IsReadable(ref, ref + 8) THEN (* desc: amd64 — слот 8 байт; читаем младшую половину (арена < 4 ГБ) *)
\t\t\t\t\tS.GET(ref, p); INC(ref, 8);
\t\t\t\t\tok := IsReadable(p + 2 * 4, p + 3 * 4) (* desc.id *)""", f"""\t\t\t\t{marker}
\t\t\t\tIF IsReadable(ref, ref + 7) THEN
\t\t\t\t\tS.GET(ref, p); INC(ref, 8);
\t\t\t\t\tok := (p > 0) & (p <= MAX(S.ADDRESS) - 19) & IsReadable(p + 16, p + 19)""")
    replace("start, limit, offset, codePos, seen, width: INTEGER; mode: SHORTCHAR;",
            "start, limit, offset, codePos, seen, width: INTEGER; mode, kind: SHORTCHAR; desc: Type;")
    replace("""\t\t\tINC(ref); RefCh(ref, form);
\t\t\tIF form = 10X THEN INC(ref, 8) END;
\t\t\tRefNum(ref, offset); RefName(ref, name);""", """\t\t\tS.GET(ref + 1, form);
\t\t\tIF form = 10X THEN
\t\t\t\tGetRefVar(ref, kind, form, desc, offset, name);
\t\t\t\tIF kind = 0X THEN name := ''; form := 0X; RETURN 0 END
\t\t\tELSE
\t\t\t\tINC(ref, 2); RefNum(ref, offset); RefName(ref, name)
\t\t\tEND;""")
    replace("(form = 20X) OR (form = 22X) THEN", "(form = 13X) OR (form = 20X) OR (form = 22X) THEN")
    return source


if __name__ == "__main__":
    path = Path(sys.argv[1])
    path.write_text(prepare(path.read_text()))
