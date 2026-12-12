#!/usr/bin/env python3
"""Export the original StdDebug trap window for the ARM64 runtime."""
from pathlib import Path
from runpy import run_path
import sys

here = Path(__file__).resolve().parent
repo = here.parents[1]
read = run_path(str(here / "export-foundation.py"))["read"]
source = read(repo / "Std/Mod/Debug.odc")


def procedure(name):
    """Keep the original presentation procedures and their formatting."""
    start = source.index("\tPROCEDURE " + name + (";" if name == "Trap" else " "))
    end = source.index("\tEND " + name + ";", start) + len("\tEND " + name + ";")
    return source[start:end]


# Only the presentation code is needed. The original variable inspector
# uses live frame addresses and cannot run on an unwound hardware stack.
header = source[:source.index("\tIMPORT ")]
declarations = """\tIMPORT SYSTEM, Kernel, Strings, Fonts, Services, Ports, Views, Dialog, Containers,
\t\tTextModels, TextMappers, TextViews, TextRulers, Librarian, Documents, Utf;

\tTYPE
\t\tAction = POINTER TO RECORD (Services.Action)
\t\t\ttext: TextModels.Model
\t\tEND;

\tVAR out: TextMappers.Formatter;
"""

locals = """\tPROCEDURE Signed (value, modulus: LONGINT): LONGINT;
\tBEGIN
\t\tIF value >= modulus DIV 2 THEN RETURN value - modulus END;
\t\tRETURN value
\tEND Signed;

\tPROCEDURE WriteLocalValue (form: SHORTCHAR; value: LONGINT);
\tBEGIN
\t\tCASE form OF
\t\t| 0X, 4X: out.WriteInt(Signed(value, 256))
\t\t| 1X: IF value = 0 THEN out.WriteString("FALSE") ELSE out.WriteString("TRUE") END
\t\t| 2X, 3X:
\t\t\tout.WriteString("U+");
\t\t\tout.WriteIntForm(value, TextMappers.hexadecimal, 4, "0", TextMappers.hideBase)
\t\t| 5X: out.WriteInt(Signed(value, 65536))
\t\t| 6X, 22X: out.WriteInt(Signed(value, 100000000L))
\t\t| 7X: out.WriteReal(LONG(SYSTEM.VAL(SHORTREAL, SHORT(Signed(value, 100000000L)))))
\t\t| 8X: out.WriteReal(SYSTEM.VAL(REAL, value))
\t\t| 9X: out.WriteSet(SYSTEM.VAL(SET, SHORT(Signed(value, 100000000L))))
\t\t| 0AX: out.WriteInt(value)
\t\t| 0CX, 0DX, 0EX, 13X, 20X:
\t\t\tIF value = 0 THEN out.WriteString("NIL") ELSE WriteHex(value) END
\t\tEND
\tEND WriteLocalValue;

\tPROCEDURE WriteTrapArray (frame, ordinal: INTEGER);
\t\tVAR values: ARRAY 8 OF LONGINT; available: SET; form: SHORTCHAR; count, n, i: INTEGER;
\tBEGIN
\t\tIF ~Kernel.GetTrapArray(frame, ordinal, form, values, available, count) OR (available = {}) THEN
\t\t\tout.WriteString("<unavailable>"); RETURN
\t\tEND;
\t\tn := MIN(count, LEN(values)); out.WriteChar("[");
\t\tFOR i := 0 TO n - 1 DO
\t\t\tIF i > 0 THEN out.WriteString(", ") END;
\t\t\tIF i IN available THEN WriteLocalValue(form, values[i]) ELSE out.WriteChar("?") END
\t\tEND;
\t\tIF n < count THEN out.WriteString(", ...") END;
\t\tout.WriteChar("]")
\tEND WriteTrapArray;

\tPROCEDURE WriteTrapRecord (frame, ordinal: INTEGER);
\t\tVAR fields: ARRAY 8 OF Kernel.TrapField; count, i: INTEGER; more: BOOLEAN;
\tBEGIN
\t\tcount := Kernel.GetTrapRecord(frame, ordinal, fields, more);
\t\tIF count <= 0 THEN out.WriteString("<unavailable>"); RETURN END;
\t\tout.WriteChar("{");
\t\tFOR i := 0 TO count - 1 DO
\t\t\tIF i > 0 THEN out.WriteString(", ") END;
\t\t\tout.WriteString(fields[i].name); out.WriteString(" = ");
\t\t\tIF fields[i].available THEN WriteLocalValue(fields[i].form, fields[i].value) ELSE out.WriteChar("?") END
\t\tEND;
\t\tIF more THEN out.WriteString(", ...") END;
\t\tout.WriteChar("}")
\tEND WriteTrapRecord;

\tPROCEDURE ShowLocals (frame: INTEGER);
\t\tCONST displayLimit = 32;
\t\tVAR index, status, res: INTEGER; raw: Kernel.Utf8Name; name: Kernel.Name;
\t\t\tform: SHORTCHAR; value: LONGINT;
\tBEGIN
\t\tindex := 0;
\t\tstatus := Kernel.GetTrapLocal(frame, index, raw, form, value);
\t\tWHILE (status # 0) & (index < displayLimit) DO
\t\t\tUtf.Utf8ToString(raw, name, res);
\t\t\tout.WriteString("    "); out.WriteString(name); out.WriteString(" = ");
\t\t\tIF (status = 1) & (form = 11X) THEN WriteTrapRecord(frame, index)
\t\t\tELSIF (status = 1) & (form = 12X) THEN WriteTrapArray(frame, index)
\t\t\tELSIF status = 1 THEN WriteLocalValue(form, value)
\t\t\tELSE out.WriteString("<unavailable>")
\t\t\tEND;
\t\t\tout.WriteLn;
\t\t\tINC(index);
\t\t\tstatus := Kernel.GetTrapLocal(frame, index, raw, form, value)
\t\tEND;
\t\tIF status # 0 THEN out.WriteString("    ... more locals"); out.WriteLn END
\tEND ShowLocals;
"""

stack = """\tPROCEDURE ShowStack;
\t\tVAR index, status, pos: INTEGER; module, proc: Kernel.Name;
\tBEGIN
\t\tindex := 0;
\t\tstatus := Kernel.GetTrapFrame(index, module, proc, pos);
\t\tIF status = -1 THEN
\t\t\tout.WriteString("PC = "); WriteHex(Kernel.pc); out.WriteLn;
\t\t\tRETURN
\t\tEND;
\t\tWHILE status = 1 DO
\t\t\tout.WriteInt(index); out.WriteString(": ");
\t\t\tIF module = "" THEN out.WriteString("<system>")
\t\t\tELSE
\t\t\t\tout.WriteString(module);
\t\t\t\tIF proc # "" THEN out.WriteChar("."); out.WriteString(proc) END
\t\t\tEND;
\t\t\tIF pos >= 0 THEN out.WriteString(" [@="); out.WriteInt(pos); out.WriteChar("]") END;
\t\t\tout.WriteLn; ShowLocals(index);
\t\t\tINC(index);
\t\t\tstatus := Kernel.GetTrapFrame(index, module, proc, pos)
\t\tEND;
\t\tIF status = -2 THEN out.WriteString("... stack walk truncated"); out.WriteLn END
\tEND ShowStack;
"""

trap_message = """\tPROCEDURE GetTrapMsg (OUT msg: ARRAY OF CHAR);
\t\tVAR modName, procName, subsystem, tail: Kernel.Name; pos: INTEGER;
\t\t\tnumber: ARRAY 12 OF CHAR;
\t\t\tkey: ARRAY 3 * Kernel.nameLen + LEN(number) + 4 OF CHAR;
\t\t\tn: INTEGER;

\t\tPROCEDURE Append (IN part: ARRAY OF CHAR);
\t\t\tVAR i: INTEGER;
\t\tBEGIN
\t\t\tFOR i := 0 TO LEN(part$) - 1 DO key[n] := part[i]; INC(n) END;
\t\t\tkey[n] := 0X
\t\tEND Append;

\tBEGIN
\t\tmsg := "";
\t\tIF (Kernel.GetTrapFrame(0, modName, procName, pos) = 1) & (procName # "") THEN
\t\t\tLibrarian.lib.SplitName(modName, subsystem, tail);
\t\t\tStrings.IntToString(Kernel.err, number);
\t\t\tn := 0; Append("#"); Append(subsystem); Append(":");
\t\t\tAppend(tail); Append("."); Append(procName); Append("."); Append(number);
\t\t\tDialog.MapString(key, msg);
\t\t\tIF Dialog.mapRes # 0 THEN msg := "" END
\t\tEND
\tEND GetTrapMsg;
"""

action = """\tPROCEDURE OpenProtected (adr, _, __: SYSTEM.ADDRESS);
\t\tVAR a: Action;
\tBEGIN
\t\ta := SYSTEM.VAL(Action, adr);
\t\tOpenViewer(a.text, "#Dev:Trap", NewRuler())
\tEND OpenProtected;

\tPROCEDURE (a: Action) Do;
\tBEGIN
\t\t(* Keep the guard set until reporting any failure to open has finished. *)
\t\tKernel.SetTrapGuard(TRUE);
\t\tKernel.Try(OpenProtected, SYSTEM.VAL(SYSTEM.ADDRESS, a), 0, 0);
\t\tKernel.SetTrapGuard(FALSE)
\tEND Do;
"""

# Give the auxiliary document finite initial dimensions. The text view's
# default height otherwise denotes an unbounded page.
open_viewer = procedure("OpenViewer").replace(
    "Views.OpenAux(v, title)",
    "Views.OpenAux(Documents.dir.New(v, 140 * Ports.mm, 90 * Ports.mm), title)",
)

parts = [
    header, declarations, procedure("NewRuler"), open_viewer,
    procedure("WriteHex"), procedure("OutString"), locals, stack, action, trap_message,
    procedure("OutAdr"), procedure("Trap"),
    "BEGIN\n\tKernel.InstallTrapViewer(Trap);\nEND StdDebug.\n",
]
(Path(sys.argv[1]) / "StdDebug.cp").write_text("\n\n".join(parts), encoding="utf-8")
