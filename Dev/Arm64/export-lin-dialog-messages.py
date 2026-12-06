#!/usr/bin/env python3
"""Port original LinDialog modal Show/Get/Dirty hooks with fixed GTK2 calls."""
from pathlib import Path
from runpy import run_path
import sys

read = run_path(str(Path(__file__).with_name("export-foundation.py")))["read"]
repo = Path(__file__).resolve().parents[2]
source = read(repo / "Lin/Mod/Dialog.odc").replace("\ufffc", "")

def proc(prefix, name):
    start = source.index("PROCEDURE " + prefix + name)
    end = "END " + name + ";"
    return source[start:source.index(end,start)+len(end)]

show = proc("(h: ShowHook) ", "ShowParamMsg")
show = show.replace("us: GLib.PString;", "")
start = show.index("us := GLib.g_utf16_to_utf8")
end = show.index("res := RunDialog", start)
show = show[:start]+'''dlg := NewMessage(st,Gtk.GTK_MESSAGE_INFO,Gtk.GTK_BUTTONS_OK);
        IF dlg=NIL THEN RETURN END;
        '''+show[end:]
show = show.replace("RunDialog(dlg)", "LinDialogChooser.RunDialog(dlg)")
status = proc("(h: ShowHook) ", "ShowParamStatus").replace(
    "StdMenus.SetStatus(mapped)", "IF statusSink#NIL THEN statusSink(mapped) ELSE Log.String(mapped); Log.Ln END")
confirm = proc("(hook: DialogGetHook) ", "GetOK")
confirm = confirm.replace("us: GLib.PString;", "")
start = confirm.index("us := GLib.g_utf16_to_utf8")
end = confirm.index("r := RunDialog", start)
confirm = confirm[:start]+'''dlg := NewMessage(st,type,buttons);
        res:=0; IF dlg=NIL THEN RETURN END;
        IF (Dialog.yes IN form)&(Dialog.cancel IN form) THEN AddCancel(dlg) END;
        '''+confirm[end:]
confirm = confirm.replace("RunDialog(dlg)", "LinDialogChooser.RunDialog(dlg)")
confirm = confirm.replace("ELSE res := 0", "ELSE IF Dialog.cancel IN form THEN res:=Dialog.cancel ELSE res:=0 END")
dirty = proc("", "DirtyHook").replace("us: GLib.PString;", "")
start = dirty.index("us := GLib.g_utf16_to_utf8")
end = dirty.index("r := RunDialog", start)
dirty = dirty[:start]+'''dlg:=NewMessage(text,Gtk.GTK_MESSAGE_QUESTION,Gtk.GTK_BUTTONS_YES_NO);
        action:=StdCmds.cancel; IF dlg=NIL THEN RETURN END;
        AddCancel(dlg);
        '''+dirty[end:]
dirty = dirty.replace("RunDialog(dlg)", "LinDialogChooser.RunDialog(dlg)")
color = proc("(hook: DialogGetHook) ", "GetColor")
color = color.replace("set := FALSE;", "set := FALSE; out:=in;")
color = color.replace('colorDialog := Gtk.gtk_color_selection_dialog_new("Color");', 'colorDialog := Gtk.gtk_color_selection_dialog_new("Color"); IF colorDialog=NIL THEN RETURN END;')
color = color.replace("colorDialog.colorsel", "Gtk.gtk_color_selection_dialog_get_color_selection(colorDialog)")
color = color.replace("colorDialog), color)", "colorDialog), SYSTEM.ADR(color[0]))")
color = color.replace("res := RunDialog", "res := LinDialogChooser.RunDialog")
color = color.replace("color[0]*255", "color[0]*255+0.5").replace("color[1]*255", "color[1]*255+0.5").replace("color[2]*255", "color[2]*255+0.5")
# Raw GTK-owned string is copied to a tagged array before parsing, then freed.
font = proc("(hook: DialogGetHook) ", "GetFont")
font = font.replace("s: ARRAY 256 OF SHORTCHAR;", "s: ARRAY 256 OF SHORTCHAR; copy: POINTER TO ARRAY OF SHORTCHAR; n,i: INTEGER; ch: SHORTCHAR;")
font = font.replace("fsDialog := Gtk.gtk_font_selection_dialog_new(s);", "IF res#0 THEN RETURN END;\n        fsDialog := Gtk.gtk_font_selection_dialog_new(SYSTEM.VAL(Gtk.PString,SYSTEM.ADR(s[0])));")
font = font.replace("fn := Gtk.gtk_font_selection_dialog_get_font_name(fsDialog);", "fn := SYSTEM.VAL(GLib.PString,Gtk.gtk_font_selection_dialog_get_font_name(fsDialog));")
font = font.replace("HostFonts.MakePangoString", "IF fsDialog=NIL THEN RETURN END; HostFonts.MakePangoString")
font = font.replace("MakePangoString(typeface$", "MakePangoString(typeface")
font = font.replace("res := RunDialog", "res := LinDialogChooser.RunDialog")
font = font.replace("HostFonts.ParsePangoString(fn$, typeface,  size, style, weight);\n\t\t\t\tset := TRUE", '''IF fn#NIL THEN
                    n:=0; SYSTEM.GET(SYSTEM.VAL(SYSTEM.ADDRESS,fn),ch);
                    WHILE ch#0X DO INC(n); SYSTEM.GET(SYSTEM.VAL(SYSTEM.ADDRESS,fn)+n,ch) END;
                    NEW(copy,n+1);
                    FOR i:=0 TO n DO SYSTEM.GET(SYSTEM.VAL(SYSTEM.ADDRESS,fn)+i,copy[i]) END;
                    GLib.g_free(SYSTEM.VAL(GLib.gpointer,fn));
                    HostFonts.ParsePangoString(copy^, typeface,size,style,weight);
                    set := TRUE
                END''')
out = """MODULE LinDialogMessages;
IMPORT SYSTEM, Dialog, Files, Views, Ports, Windows, Fonts, Utf,
        StdCmds, Gtk:=LinGtk2Gtk, GLib:=LinGtk2GLib, HostFonts:=LinFonts,
        LinDialogChooser, LinDialogHooks, Log:=DevCompilerLog;
CONST dirtyString="#Std:SaveChanges";
TYPE ShowHook = POINTER TO RECORD (Dialog.ShowHook) END;
 DialogGetHook = POINTER TO RECORD (Dialog.GetHook) END;
 StatusSink* = PROCEDURE (IN line: ARRAY OF CHAR);
VAR statusSink: StatusSink;

PROCEDURE SetStatusSink*(sink: StatusSink);
BEGIN statusSink:=sink END SetStatusSink;

PROCEDURE NewMessage(IN text: ARRAY OF CHAR; type,buttons: INTEGER): Gtk.GtkMessageDialog;
VAR utf,escaped: GLib.PString; dlg: Gtk.GtkMessageDialog;
BEGIN
 utf:=GLib.g_utf16_to_utf8(text,-1,NIL,NIL,NIL);
 IF utf=NIL THEN RETURN NIL END;
 escaped:=GLib.g_markup_escape_text(utf,-1);
 GLib.g_free(SYSTEM.VAL(GLib.gpointer,utf));
 IF escaped=NIL THEN RETURN NIL END;
 dlg:=Gtk.gtk_message_dialog_new(NIL,Gtk.GTK_DIALOG_MODAL+Gtk.GTK_DIALOG_DESTROY_WITH_PARENT,type,buttons,NIL);
 IF dlg#NIL THEN Gtk.gtk_message_dialog_set_markup(dlg,SYSTEM.VAL(Gtk.PString,escaped)) END;
 GLib.g_free(SYSTEM.VAL(GLib.gpointer,escaped));
 RETURN dlg
END NewMessage;

PROCEDURE AddCancel(dlg: Gtk.GtkMessageDialog);
VAR b: Gtk.GtkWidget;
BEGIN b:=Gtk.gtk_dialog_add_button(dlg,"gtk-cancel",Gtk.GTK_RESPONSE_CANCEL); ASSERT(b#NIL)
END AddCancel;
""" + "\n\n".join((show,status,confirm,dirty,color,font)) + """
PROCEDURE (h: DialogGetHook) GetIntSpec(IN defType: Files.Type; VAR loc: Files.Locator; OUT name: Files.Name);
BEGIN name:=""; LinDialogChooser.GetFileSpec(LinDialogChooser.open,loc,name) END GetIntSpec;

PROCEDURE (h: DialogGetHook) GetExtSpec(IN defName: Files.Name; IN defType: Files.Type; VAR loc: Files.Locator; OUT name: Files.Name);
BEGIN name:=defName; LinDialogChooser.GetFileSpec(LinDialogChooser.save,loc,name) END GetExtSpec;

PROCEDURE Install*;
VAR show: ShowHook; get: DialogGetHook;
BEGIN
 NEW(show); Dialog.SetShowHook(show); NEW(get); Dialog.SetGetHook(get); StdCmds.stdDirtyHook:=DirtyHook
END Install;

BEGIN Install
END LinDialogMessages.
"""
(Path(sys.argv[1]) / "LinDialogMessages.cp").write_text("\n".join(line.rstrip() for line in out.splitlines())+"\n", encoding="utf-8")
