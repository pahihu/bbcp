MODULE NativeLinDialogChooser;
IMPORT SYSTEM, Kernel, Files, Dialog, LinDialogChooser, Gtk:=LinGtk2Gtk,
 GLib:=LinGtk2GLib, Boot:=DarwinGtk2Native, Log:=DevCompilerLog;
VAR dlg: Gtk.GtkFileChooserDialog;
    expected: ARRAY 4096 OF CHAR;
    ticks, answer: INTEGER;

PROCEDURE [ccall] Respond(data: GLib.gpointer): GLib.gboolean;
VAR path: ARRAY 4096 OF CHAR;
BEGIN
 INC(ticks);
 IF (answer=Gtk.GTK_RESPONSE_CANCEL) OR (ticks>100) THEN
  Gtk.gtk_dialog_response(dlg,Gtk.GTK_RESPONSE_CANCEL)
 ELSIF LinDialogChooser.SelectedPath(dlg,path) THEN
  IF path=expected THEN Gtk.gtk_dialog_response(dlg,answer) END
 END;
 RETURN 1
END Respond;

PROCEDURE Try(mode: INTEGER; IN initial: Files.Name; IN selected: ARRAY OF CHAR; response: INTEGER);
VAR loc: Files.Locator; name: Files.Name; path: ARRAY 4096 OF CHAR;
    id: GLib.guint; r: INTEGER; f: Files.File;
BEGIN
 loc:=Files.dir.This(""); name:=initial; expected:=selected$; ticks:=0; answer:=response;
 dlg:=LinDialogChooser.NewChooser(mode,"BBCP ARM64 file chooser");
 ASSERT(dlg#NIL); ASSERT(LinDialogChooser.Configure(dlg,mode,loc,name));
 id:=GLib.g_timeout_add(100,SYSTEM.ADR(Respond),0); ASSERT(id#0);
 r:=LinDialogChooser.RunDialog(dlg);
 ASSERT(GLib.g_source_remove(id)#0);
 LinDialogChooser.Complete(mode,r,dlg,loc,name);
 Gtk.gtk_widget_destroy(dlg); dlg:=NIL;
 ASSERT(r=response);
 IF response=Gtk.GTK_RESPONSE_OK THEN
  ASSERT(loc#NIL); Dialog.GetLocPath(loc,path); ASSERT(loc.res=0);
  IF mode=LinDialogChooser.folder THEN ASSERT((name="")&(path=expected))
  ELSE
   ASSERT(name=initial);
   IF mode=LinDialogChooser.open THEN
    f:=Files.dir.Old(loc,name,Files.shared); ASSERT(f#NIL); ASSERT(f.Length()>0); f.Close
   END
  END
 ELSE ASSERT((loc=NIL)&(name=""))
 END
END Try;

PROCEDURE Run*;
VAR root: Files.Locator; cwd,selected: ARRAY 4096 OF CHAR; n,i: INTEGER; accented: Files.Name;
BEGIN
 ASSERT(Boot.InitCheck(0,0)#0);
 root:=Files.dir.This(""); Dialog.GetLocPath(root,cwd); ASSERT(root.res=0);
 n:=LEN(cwd$); FOR i:=0 TO n-1 DO selected[i]:=cwd[i] END;
 selected[n]:="/"; INC(n);
 selected[n]:="K"; selected[n+1]:="e"; selected[n+2]:="r"; selected[n+3]:="n";
 selected[n+4]:="e"; selected[n+5]:="l"; selected[n+6]:="."; selected[n+7]:="c"; selected[n+8]:="p"; selected[n+9]:=0X;
 Log.String("GTK2 open dialog"); Log.Ln;
 Try(LinDialogChooser.open,"Kernel.cp",selected,Gtk.GTK_RESPONSE_OK);
 selected[n]:="n"; selected[n+1]:="e"; selected[n+2]:="w"; selected[n+3]:="."; selected[n+4]:="t"; selected[n+5]:="x"; selected[n+6]:="t"; selected[n+7]:=0X;
 Log.String("GTK2 save dialog"); Log.Ln;
 Try(LinDialogChooser.save,"new.txt",selected,Gtk.GTK_RESPONSE_OK);
 accented:="a.txt"; accented[0]:=00E1X;
 selected[n]:=00E1X; selected[n+1]:="."; selected[n+2]:="t"; selected[n+3]:="x"; selected[n+4]:="t"; selected[n+5]:=0X;
 Log.String("GTK2 accented save filename"); Log.Ln;
 Try(LinDialogChooser.save,accented,selected,Gtk.GTK_RESPONSE_OK);
 Log.String("GTK2 folder dialog"); Log.Ln;
 Try(LinDialogChooser.folder,"",cwd,Gtk.GTK_RESPONSE_OK);
 Log.String("GTK2 cancel dialog"); Log.Ln;
 Try(LinDialogChooser.open,"Kernel.cp","",Gtk.GTK_RESPONSE_CANCEL);
 Kernel.Collect;
 Log.String("Original LinDialog chooser: GTK2 modal open/save/folder/cancel, native path ownership and locator conversion OK"); Log.Ln
END Run;
END NativeLinDialogChooser.
