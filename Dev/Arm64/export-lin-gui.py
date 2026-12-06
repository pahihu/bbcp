#!/usr/bin/env python3
"""Port original LinGui message-box policy to the shared native GTK2 ABI."""
from pathlib import Path
from runpy import run_path
import sys

read = run_path(str(Path(__file__).with_name("export-foundation.py")))["read"]
repo = Path(__file__).resolve().parents[2]
s = read(repo / "Lin/Mod/Gui.odc").replace("\ufffc", "")

def section(start, end):
    return s[s.index(start):s.index(end, s.index(start)) + len(end)]

constants = section("mbClose = -1", "mbNo = 5;")
diagnostics = section("errString: PROCEDURE", "END Msg;")
policy = section("bt := 2;", "END;")
responses = section("CASE res OF", "RETURN res")
out = """MODULE LinGui;
(* Original Linux message-box policy, shared GTK2 foreign interfaces.
   The native resolver owns library loading and Darwin signal handling. *)
IMPORT SYSTEM, Gtk:=LinGtk2Gtk, Gdk:=LinGtk2Gdk, GLib:=LinGtk2GLib,
    Bootstrap:=DarwinGtk2Native, Log:=DevCompilerLog;
CONST
    """ + constants + """
VAR
    ready-: BOOLEAN;
    """ + diagnostics + """
PROCEDURE Init*(): BOOLEAN;
BEGIN
    IF ~ready THEN
        ready:=Bootstrap.InitCheck(0,0)#0;
        IF ~ready THEN Msg("LinGui: gtk init error") END
    END;
    RETURN ready
END Init;

PROCEDURE Start*;
BEGIN ASSERT(Init()) END Start;

PROCEDURE MessageBox*(title,msg: ARRAY OF CHAR; buttons: SET): INTEGER;
VAR res,bt: INTEGER; dlg: Gtk.GtkMessageDialog;
    utf,escaped,caption: GLib.PString;
BEGIN
    IF ~ready THEN RETURN mbClose END;
    """ + policy + """
    utf:=GLib.g_utf16_to_utf8(msg,-1,NIL,NIL,NIL);
    IF utf=NIL THEN RETURN mbClose END;
    escaped:=GLib.g_markup_escape_text(utf,-1);
    GLib.g_free(SYSTEM.VAL(GLib.gpointer,utf));
    IF escaped=NIL THEN RETURN mbClose END;
    caption:=GLib.g_utf16_to_utf8(title,-1,NIL,NIL,NIL);
    IF caption=NIL THEN
        GLib.g_free(SYSTEM.VAL(GLib.gpointer,escaped)); RETURN mbClose
    END;
    dlg:=Gtk.gtk_message_dialog_new(NIL,{0,1},1,bt,NIL);
    IF dlg#NIL THEN
        Gtk.gtk_message_dialog_set_markup(dlg,SYSTEM.VAL(Gtk.PString,escaped));
        Gtk.gtk_window_set_title(dlg,SYSTEM.VAL(Gtk.PString,caption))
    END;
    GLib.g_free(SYSTEM.VAL(GLib.gpointer,escaped));
    GLib.g_free(SYSTEM.VAL(GLib.gpointer,caption));
    IF dlg=NIL THEN RETURN mbClose END;
    res:=Gtk.gtk_dialog_run(dlg);
    Gtk.gtk_widget_destroy(dlg);
    """ + responses + """
END MessageBox;

PROCEDURE Beep*;
BEGIN IF ready THEN Gdk.gdk_beep END END Beep;

BEGIN
    SetErr(Log.String,Log.Ln)
END LinGui.
"""
(Path(sys.argv[1]) / "LinGui.cp").write_text(out, encoding="utf-8")
