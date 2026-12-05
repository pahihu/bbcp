#!/usr/bin/env python3
"""Port the original LinDialog chooser, using fixed GTK2 calls and native locators."""
from pathlib import Path
from runpy import run_path
import sys

read = run_path(str(Path(__file__).with_name("export-foundation.py")))["read"]
repo = Path(__file__).resolve().parents[2]
source = read(repo / "Lin/Mod/Dialog.odc").replace("\ufffc", "")

def procedure(name):
    start = source.index("PROCEDURE " + name)
    end = "END " + name.split("(")[0].split("*")[0].strip() + ";"
    return source[start:source.index(end, start)+len(end)]

# Keep the original modal run and converter wrappers; the platform adapter
# below replaces just the widget construction and filename ownership details.
run = procedure("RunDialog").replace("RunDialog(", "RunDialog*(")
wrappers = procedure("GetIntSpec*") + "\n" + procedure("GetExtSpec*")
wrappers = wrappers.replace("FindConverter(name,conv)", "LinDialogPaths.FindConverter(name,conv)")
out = """MODULE LinDialogChooser;
IMPORT SYSTEM, Dialog, Files, Stores, Converters, Utf, Services,
       Gtk:=LinGtk2Gtk, GLib:=LinGtk2GLib, LinDialogLoc, LinDialogPaths;
CONST open*=0; save*=1; folder*=2;
TYPE OpenAction = RECORD (Services.SafeAction)
 mode: INTEGER; title: ARRAY 256 OF CHAR; dlg: Gtk.GtkFileChooserDialog
END;
VAR hist: ARRAY 4096 OF CHAR;

PROCEDURE NewChooser*(mode: INTEGER; IN title: ARRAY OF CHAR): Gtk.GtkFileChooserDialog;
VAR s: ARRAY 256 OF SHORTCHAR; res: INTEGER; dlg: Gtk.GtkFileChooserDialog; button: Gtk.GtkWidget;
BEGIN
 ASSERT((mode>=open)&(mode<=folder));
 Utf.StringToUtf8(title,s,res); IF res#0 THEN RETURN NIL END;
 dlg:=Gtk.gtk_file_chooser_dialog_new(SYSTEM.VAL(Gtk.PString,SYSTEM.ADR(s[0])),NIL,mode,NIL);
 IF dlg#NIL THEN
  CASE mode OF
  | open: button:=Gtk.gtk_dialog_add_button(dlg,"gtk-open",Gtk.GTK_RESPONSE_OK)
  | save: button:=Gtk.gtk_dialog_add_button(dlg,"gtk-save",Gtk.GTK_RESPONSE_OK)
  | folder: button:=Gtk.gtk_dialog_add_button(dlg,"gtk-ok",Gtk.GTK_RESPONSE_OK)
  END;
  ASSERT(button#NIL);
  button:=Gtk.gtk_dialog_add_button(dlg,"gtk-cancel",Gtk.GTK_RESPONSE_CANCEL); ASSERT(button#NIL)
 END;
 RETURN dlg
END NewChooser;

PROCEDURE (VAR a: OpenAction) Do;
BEGIN a.dlg:=NewChooser(a.mode,a.title) END Do;

(* Preserve the original Services.Try boundary around GTK construction. *)
PROCEDURE CreateProtected*(mode: INTEGER; IN title: ARRAY OF CHAR): Gtk.GtkFileChooserDialog;
VAR a: OpenAction;
BEGIN
 IF LEN(title$)>=LEN(a.title) THEN RETURN NIL END;
 a.mode:=mode; a.title:=title$; a.dlg:=NIL;
 Services.Try(a);
 IF a.trapped THEN RETURN NIL END;
 RETURN a.dlg
END CreateProtected;

PROCEDURE NativeName(IN path: ARRAY OF CHAR): GLib.PString;
VAR s: POINTER TO ARRAY OF SHORTCHAR; p: GLib.PString; res: INTEGER;
BEGIN
 NEW(s,3*LEN(path$)+1); Utf.StringToUtf8(path,s^,res);
 IF res#0 THEN RETURN NIL END;
 p:=GLib.g_filename_from_utf8(SYSTEM.VAL(GLib.PString,SYSTEM.ADR(s[0])),-1,NIL,NIL,NIL);
 RETURN p
END NativeName;

PROCEDURE Configure*(dlg: Gtk.GtkFileChooserDialog; mode: INTEGER; loc: Files.Locator; IN name: Files.Name): BOOLEAN;
VAR path: ARRAY 4096 OF CHAR; full: ARRAY 4352 OF CHAR; s: ARRAY 768 OF SHORTCHAR;
    p: GLib.PString; n,i,m,res: INTEGER;
BEGIN
 ASSERT(dlg#NIL);
 Dialog.CheckHostLoc(loc);
 IF (loc#NIL)&(loc.res=0) THEN Dialog.GetLocPath(loc,path)
 ELSIF hist#"" THEN path:=hist$
 ELSE Dialog.GetLocPath(Files.dir.This(""),path)
 END;
 IF path="" THEN RETURN FALSE END;
 p:=NativeName(path); IF p=NIL THEN RETURN FALSE END;
 res:=Gtk.gtk_file_chooser_set_current_folder(dlg,SYSTEM.VAL(Gtk.PString,p));
 GLib.g_free(SYSTEM.VAL(GLib.gpointer,p)); IF res=0 THEN RETURN FALSE END;
 IF mode=save THEN
  Utf.StringToUtf8(name,s,res); IF res#0 THEN RETURN FALSE END;
  Gtk.gtk_file_chooser_set_current_name(dlg,s)
 ELSIF (mode=open)&(name#"") THEN
  n:=LEN(path$); m:=LEN(name$);
  FOR i:=0 TO n-1 DO full[i]:=path[i] END;
  IF full[n-1]#"/" THEN full[n]:="/"; INC(n) END;
  IF n+m>=LEN(full) THEN RETURN FALSE END;
  FOR i:=0 TO m-1 DO full[n+i]:=name[i] END; full[n+m]:=0X;
  p:=NativeName(full); IF p=NIL THEN RETURN FALSE END;
  res:=Gtk.gtk_file_chooser_set_filename(dlg,SYSTEM.VAL(Gtk.PString,p));
  GLib.g_free(SYSTEM.VAL(GLib.gpointer,p))
  (* Failure to preselect a file is not cancellation of the chooser. *)
 END;
 RETURN TRUE
END Configure;

(* GTK returns an allocated native-filename string. Convert it with GLib,
   copy before entering tagged Utf, and free both foreign allocations. *)
PROCEDURE SelectedPath*(dlg: Gtk.GtkFileChooserDialog; OUT path: ARRAY OF CHAR): BOOLEAN;
VAR native,utf: GLib.PString; n: LONGINT; i,res: INTEGER;
    bytes: POINTER TO ARRAY OF SHORTCHAR; wide: POINTER TO ARRAY OF CHAR;
BEGIN
 ASSERT(LEN(path)>0); path:="";
 native:=SYSTEM.VAL(GLib.PString,Gtk.gtk_file_chooser_get_filename(dlg));
 IF native=NIL THEN RETURN FALSE END;
 utf:=GLib.g_filename_to_utf8(native,-1,NIL,n,NIL);
 GLib.g_free(SYSTEM.VAL(GLib.gpointer,native));
 IF utf=NIL THEN RETURN FALSE END;
 IF (n<0) OR (n>16384) THEN GLib.g_free(SYSTEM.VAL(GLib.gpointer,utf)); RETURN FALSE END;
 NEW(bytes,SHORT(n)+1); NEW(wide,SHORT(n)+1);
 FOR i:=0 TO SHORT(n) DO SYSTEM.GET(SYSTEM.VAL(SYSTEM.ADDRESS,utf)+i,bytes[i]) END;
 GLib.g_free(SYSTEM.VAL(GLib.gpointer,utf));
 Utf.Utf8ToString(bytes^,wide^,res);
 IF (res#0) OR (LEN(wide^$)>=LEN(path)) THEN RETURN FALSE END;
 path:=wide^$; RETURN path#""
END SelectedPath;

PROCEDURE Complete*(mode,response: INTEGER; dlg: Gtk.GtkFileChooserDialog;
                    VAR loc: Files.Locator; VAR name: Files.Name);
VAR path,dir: ARRAY 4096 OF CHAR;
BEGIN
 loc:=NIL; name:="";
 IF response#Gtk.GTK_RESPONSE_OK THEN RETURN END;
 IF ~SelectedPath(dlg,path) THEN RETURN END;
 IF mode=folder THEN dir:=path$
 ELSE LinDialogPaths.SplitFileName(path,name,dir); IF name="" THEN RETURN END
 END;
 loc:=Files.dir.This(dir); Dialog.CheckHostLoc(loc);
 IF loc.res#0 THEN loc:=NIL; name:=""; RETURN END;
 Dialog.GetLocPath(loc,hist);
 IF loc.res#0 THEN loc:=NIL; name:="" END
END Complete;
""" + run + """
PROCEDURE GetFileSpecTitle*(mode: INTEGER; IN supplied: ARRAY OF CHAR; VAR loc: Files.Locator; VAR name: Files.Name);
VAR title: ARRAY 256 OF CHAR; dlg: Gtk.GtkFileChooserDialog; response: INTEGER;
BEGIN
 IF supplied#"" THEN Dialog.MapString(supplied,title)
 ELSE CASE mode OF
 | open: Dialog.MapString("#System:OpenFile",title)
 | save: Dialog.MapString("#System:SaveAs",title)
 | folder: Dialog.MapString("#System:Choose folder",title)
 END END;
 dlg:=CreateProtected(mode,title);
 IF dlg=NIL THEN loc:=NIL; name:=""; RETURN END;
 response:=Gtk.GTK_RESPONSE_CANCEL;
 IF Configure(dlg,mode,loc,name) THEN response:=RunDialog(dlg) END;
 Complete(mode,response,dlg,loc,name); Gtk.gtk_widget_destroy(dlg)
END GetFileSpecTitle;
PROCEDURE GetFileSpec*(mode: INTEGER; VAR loc: Files.Locator; VAR name: Files.Name);
BEGIN GetFileSpecTitle(mode,"",loc,name) END GetFileSpec;
""" + wrappers + """
BEGIN hist:=""; LinDialogLoc.Install
END LinDialogChooser.
"""
(Path(sys.argv[1]) / "LinDialogChooser.cp").write_text(out, encoding="utf-8")
