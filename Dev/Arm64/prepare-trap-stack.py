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


def prepare(source):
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


if __name__ == "__main__":
    path = Path(sys.argv[1])
    path.write_text(prepare(path.read_text()))
