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
# Use GTK's clipboard object API on both X11 and Quartz. Its owner
# identity prevents stale snapshots from shadowing external text.
replace("SYSTEM, Utf,", "SYSTEM, Utf, Native := LinClipboardNative, GLib := LinGtk2GLib,")
start = source.index("    PROCEDURE Register* (")
end = source.index("\n\tPROCEDURE (hook: ClipboardHook) Register*", start)
source = source[:start] + """    PROCEDURE [ccall] ClipboardGet(c: Gtk.GtkClipboard; VAR data: Gtk.GtkSelectionData;
        info: INTEGER; owner: SYSTEM.ADDRESS);
    BEGIN ConvertCopyData(data) END ClipboardGet;

    PROCEDURE [ccall] ClipboardClear(c: Gtk.GtkClipboard; owner: SYSTEM.ADDRESS);
    BEGIN curClip := NIL END ClipboardClear;

    PROCEDURE Register* (v: Views.View; w,h: INTEGER; isSingle: BOOLEAN);
        VAR c: Gtk.GtkClipboard; targets: ARRAY 2 OF Native.Target;
            textName: ARRAY 12 OF SHORTCHAR; viewName: ARRAY 28 OF SHORTCHAR;
            owner: SYSTEM.ADDRESS; n: INTEGER;
    BEGIN
        owner := SYSTEM.VAL(SYSTEM.ADDRESS, HostWindows.first);
        IF owner = 0 THEN RETURN END;
        c := Gtk.gtk_clipboard_get(clipboardAtom);
        viewName := "application/x-blackbox-view";
        targets[0].name := SYSTEM.ADR(viewName[0]); targets[0].flags := 0; targets[0].info := 0;
        n := 1;
        IF v IS TextViews.View THEN
            textName := "UTF8_STRING";
            targets[1].name := SYSTEM.ADR(textName[0]); targets[1].flags := 0; targets[1].info := 1;
            n := 2
        END;
        IF Native.gtk_clipboard_set_with_owner(c, SYSTEM.ADR(targets[0]), n,
            SYSTEM.ADR(ClipboardGet), SYSTEM.ADR(ClipboardClear), owner) # 0 THEN
            Remember(v,w,h,isSingle)
        ELSE Dialog.ShowMsg("HostClipboard.Register CLIPBOARD failed")
        END
    END Register;
""" + source[end:]
# Callbacks must be declared after ConvertCopyData.
a = source.index("    PROCEDURE [ccall] ClipboardGet")
b = source.index("\n\t(* \"selection-clear-event\" *)", a)
block = source[a:b]
source = source[:a] + source[b:]
a = source.index("\n\tPROCEDURE AtoD*")
source = source[:a] + "\n" + block + "\n" + source[a:]
a = source.index("\tPROCEDURE (hook: ClipboardHook) Paste;")
b = source.index("\n\tPROCEDURE Init;", a)
source = source[:a] + """    PROCEDURE PasteClipboard;
        VAR c: Gtk.GtkClipboard; p: SYSTEM.ADDRESS; n,i: INTEGER; ch: SHORTCHAR;
            bytes: POINTER TO ARRAY OF SHORTCHAR; msg: Controllers.EditMsg;
            ops: Controllers.PollOpsMsg;
    BEGIN
        Controllers.PollOps(ops);
        IF ~(Controllers.paste IN ops.valid) THEN RETURN END;
        c := Gtk.gtk_clipboard_get(clipboardAtom);
        msg.clipboard := TRUE; msg.view := NIL;
        IF (curClip # NIL) & (Native.gtk_clipboard_get_owner(c) # 0)
            & (Native.gtk_clipboard_get_owner(c) = SYSTEM.VAL(SYSTEM.ADDRESS, HostWindows.first)) THEN
            msg.view := Views.CopyOf(curClip.view, Views.deep);
            msg.isSingle := curClip.isSingle; msg.w := curClip.w; msg.h := curClip.h
        ELSE
            p := Native.gtk_clipboard_wait_for_text(c);
            IF p # 0 THEN
                n := 0; SYSTEM.GET(p, ch);
                WHILE (ch # 0X) & (n < 16777216) DO INC(n); SYSTEM.GET(p+n,ch) END;
                IF ch = 0X THEN
                    NEW(bytes,n+1);
                    FOR i := 0 TO n-1 DO SYSTEM.GET(p+i,bytes[i]) END;
                    bytes[n] := 0X
                ELSE bytes := NIL END;
                GLib.g_free(p);
                IF bytes # NIL THEN
                    msg.view := TextViews.dir.New(TextModels.dir.NewFromString(AtoD(bytes^, targetUTF8_STRING)));
                    msg.isSingle := FALSE; msg.w := 0; msg.h := 0
                END
            END
        END;
        IF msg.view # NIL THEN msg.op := Controllers.paste; Controllers.Forward(msg)
        ELSE Log.String("can't paste"); Log.Ln END
    END PasteClipboard;

    PROCEDURE (hook: ClipboardHook) Paste;
    BEGIN PasteClipboard END Paste;
""" + source[b:]
a = source.index("\tPROCEDURE SetSignals*;")
b = source.index("\n\tPROCEDURE Install*", a)
source = source[:a] + """    PROCEDURE SetSignals*;
    BEGIN (* GTK clipboard object owns the callbacks. *) END SetSignals;
""" + source[b:]
(Path(sys.argv[1]) / "LinClipboardNative.cp").write_text("""MODULE LinClipboardNative ["gtk2"];
IMPORT SYSTEM;
TYPE Target* = RECORD [untagged] name*: SYSTEM.ADDRESS; flags*,info*: INTEGER END;
PROCEDURE [ccall] gtk_clipboard_set_with_owner*(clipboard, targets: SYSTEM.ADDRESS;
    n: INTEGER; get, clear, owner: SYSTEM.ADDRESS): INTEGER;
PROCEDURE [ccall] gtk_clipboard_get_owner*(clipboard: SYSTEM.ADDRESS): SYSTEM.ADDRESS;
PROCEDURE [ccall] gtk_clipboard_wait_for_text*(clipboard: SYSTEM.ADDRESS): SYSTEM.ADDRESS;
END LinClipboardNative.
""", encoding="utf-8")
(Path(sys.argv[1]) / "LinClipboard.cp").write_text(source, encoding="utf-8")
