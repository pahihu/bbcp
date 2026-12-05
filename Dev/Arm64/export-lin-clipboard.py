#!/usr/bin/env python3
"""Prepare the original shared GTK2 clipboard for the LP64 native backend."""
from pathlib import Path
from runpy import run_path
import sys
read = run_path(str(Path(__file__).with_name("export-foundation.py")))["read"]
repo = Path(__file__).resolve().parents[2]
source = read(repo / "Lin/Mod/Clipboard.odc").replace("\ufffc", "")
end = "END LinClipboard."
assert source.count(end) == 1
source = source[:source.index(end)+len(end)]+"\n"

def replace(old, new, count=1):
    global source
    assert source.count(old) == count, old
    source = source.replace(old, new)

# GdkAtom is pointer-sized and Quartz need not use X11's numeric values.
replace("bbAtom-, targetUTF8_STRING, targetTEXT: Gdk.GdkAtom;",
        "bbAtom-, targetUTF8_STRING-, targetTEXT-, targetSTRING-, clipboardAtom-: Gdk.GdkAtom;")
replace("Gdk.GDK_SELECTION_CLIPBOARD", "clipboardAtom", 9)
replace("Gdk.GDK_SELECTION_TYPE_STRING", "targetSTRING", 3)
replace("Gdk.GDK_TARGET_STRING", "targetSTRING", 2)
replace('bbAtom := Gdk.gdk_atom_intern', '''clipboardAtom := Gdk.gdk_atom_intern("CLIPBOARD", 0);
        targetSTRING := Gdk.gdk_atom_intern("STRING", 0);
        bbAtom := Gdk.gdk_atom_intern''')
# guint info is application data, not the address of an atom.
replace("targetSTRING, targetSTRING);", "targetSTRING, 0);")
for i, atom in enumerate(("targetUTF8_STRING", "targetTEXT", "bbAtom"), 1):
    replace(f"{atom}, SHORT({atom}));", f"{atom}, {i});")
replace("VAR res_: INTEGER;", "VAR res_: SYSTEM.ADDRESS;")
replace("event_, user_data_: INTEGER);", "event_, user_data_: SYSTEM.ADDRESS): INTEGER;")
replace("curClip := NIL\n\tEND Clear;", "curClip := NIL; RETURN 0\n\tEND Clear;")
replace("data_: INTEGER);", "data_: SYSTEM.ADDRESS);", 2)
replace("gtk_clipboard_set_text(c, utf^, LEN(utf$))",
        "gtk_clipboard_set_text(c, SYSTEM.VAL(Gtk.PString, SYSTEM.ADR(utf[0])), LEN(utf$))")
# Preserve the original checked destination capacity without dynamic
# concatenation, which the native backend cannot yet lower.
replace("PROCEDURE Register* (", """PROCEDURE ReportEncodingError(IN text: ARRAY OF CHAR);
        VAR msg: POINTER TO ARRAY OF CHAR; i,j: INTEGER; prefix: ARRAY 25 OF CHAR;
    BEGIN
        prefix := "utf8 conversion failed: ";
        NEW(msg, LEN(prefix$) + LEN(text$) + 1);
        i := 0; WHILE prefix[i] # 0X DO msg[i] := prefix[i]; INC(i) END;
        j := 0; WHILE text[j] # 0X DO msg[i] := text[j]; INC(i); INC(j) END;
        msg[i] := 0X; Dialog.ShowMsg(msg^)
    END ReportEncodingError;

    PROCEDURE Register* (""")
replace('Dialog.ShowMsg("utf8 conversion failed: " + str$)', 'ReportEncodingError(str^)')
replace('bbViewString := "BlackBox View: " + SHORT(curClip.type);',
        '''bbViewString := "BlackBox View: ";
            i := LEN(bbViewString$); j := 0;
            ASSERT(i + LEN(curClip.type$) < LEN(bbViewString));
            WHILE curClip.type[j] # 0X DO
                bbViewString[i] := SHORT(curClip.type[j]); INC(i); INC(j)
            END;
            bbViewString[i] := 0X;''')
replace("bbViewString: ARRAY 256 OF SHORTCHAR; v: Views.View;",
        "bbViewString: ARRAY 256 OF SHORTCHAR; v: Views.View; i,j: INTEGER;")
# Keep the same local deep-copy operation, but separate it from display
# ownership so the headless regression can exercise the production path.
snapshot = """NEW(curClip);
\t\tcurClip.view := Views.CopyOf(v, Views.deep);
\t\tcurClip.w := w; curClip.h := h; curClip.isSingle := isSingle;
\t\tServices.GetTypeName(v, curClip.type);"""
replace(snapshot, "Remember(v, w, h, isSingle);")
replace("PROCEDURE Register* (", "PROCEDURE Remember* (v: Views.View; w,h: INTEGER; isSingle: BOOLEAN);\n    BEGIN\n        " + snapshot + "\n    END Remember;\n\n    PROCEDURE Register* (")
# The native backend deliberately does not call ccall procedures using
# the CP call convention; keep thin GTK entries around ordinary CP bodies.
replace("PROCEDURE [ccall] Clear* (w_: Gtk.GtkWidget; event_, user_data_: SYSTEM.ADDRESS): INTEGER;",
        """PROCEDURE ClearSnapshot*;
    BEGIN curClip := NIL END ClearSnapshot;
    PROCEDURE [ccall] Clear* (w_: Gtk.GtkWidget; event_, user_data_: SYSTEM.ADDRESS): INTEGER;""")
replace("curClip := NIL; RETURN 0", "ClearSnapshot; RETURN 0")
replace("PROCEDURE [ccall] ConvertCopy* (widget_: Gtk.GtkWidget; VAR selection_data: Gtk.GtkSelectionData; info_, time_: INTEGER; data_: SYSTEM.ADDRESS);",
        "PROCEDURE ConvertCopyData* (VAR selection_data: Gtk.GtkSelectionData);")
replace("END ConvertCopy;", """END ConvertCopyData;
    PROCEDURE [ccall] ConvertCopy* (widget_: Gtk.GtkWidget; VAR selection_data: Gtk.GtkSelectionData; info_, time_: INTEGER; data_: SYSTEM.ADDRESS);
    BEGIN ConvertCopyData(selection_data) END ConvertCopy;""")
# Preserve the original short-circuit fallback sequence with C gboolean.
replace("~Gtk.gtk_selection_convert(", "(Gtk.gtk_selection_convert(")
replace("~ Gtk.gtk_selection_convert(", "(Gtk.gtk_selection_convert(", 2)
for atom in ("targetUTF8_STRING", "targetTEXT", "targetSTRING"):
    replace(f"{atom}, Gdk.GDK_CURRENT_TIME)", f"{atom}, Gdk.GDK_CURRENT_TIME)=0)")
# Ensure explicit length and terminator for the managed conversion input.
replace("PROCEDURE AtoD (", "PROCEDURE AtoD* (")
replace("PROCEDURE ExportText (", "PROCEDURE ExportText* (")
replace("PROCEDURE ExportUtf8 (", "PROCEDURE ExportUtf8* (")
replace("NEW(s, LEN(ss$) * 4);", "NEW(s, LEN(ss$) + 1);")
replace("VAR ops: Controllers.PollOpsMsg; msg: Controllers.EditMsg;",
        "VAR ops: Controllers.PollOpsMsg; msg: Controllers.EditMsg; bytes: POINTER TO ARRAY OF SHORTCHAR; i: INTEGER;")
replace("IF selection_data.length <= 0 THEN RETURN END;",
        "IF (selection_data.length <= 0) OR (selection_data.data = NIL) OR (selection_data.format # 8) THEN RETURN END;")
replace("AtoD(selection_data.data$, selection_data.type)", "AtoD(bytes^, selection_data.type)")
replace("msg.view := TextViews.dir.New(", '''NEW(bytes, selection_data.length + 1);
                    FOR i := 0 TO selection_data.length - 1 DO
                        SYSTEM.GET(SYSTEM.VAL(SYSTEM.ADDRESS, selection_data.data) + i, bytes[i])
                    END;
                    bytes[selection_data.length] := 0X;
                    msg.view := TextViews.dir.New(''')
(Path(sys.argv[1]) / "LinClipboard.cp").write_text(source, encoding="utf-8")
