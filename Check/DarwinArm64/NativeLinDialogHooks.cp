MODULE NativeLinDialogHooks;
IMPORT SYSTEM, Kernel, Files, Views, Stores, Converters, Dialog, Services,
 LinDialogHooks, LinDialogChooser, StdCmds, Gtk:=LinGtk2Gtk, GObject:=LinGtk2GObject,
 GLib:=LinGtk2GLib, Log:=DevCompilerLog;
TYPE TestView = POINTER TO RECORD (Views.View) END;
 TestHook = POINTER TO RECORD (Views.ViewHook) END;
 Action = POINTER TO RECORD (Dialog.GetAction) accepted: BOOLEAN END;
VAR expected: ARRAY 4096 OF CHAR; answer,ticks,opens,saves,actions,traps: INTEGER;

PROCEDURE (v: TestView) Restore(f: Views.Frame; l,t,r,b: INTEGER);
BEGIN END Restore;
PROCEDURE (h: TestHook) OldView(loc: Files.Locator; VAR name: Files.Name; VAR conv: Converters.Converter): Views.View;
VAR f: Files.File; v: TestView;
BEGIN
 ASSERT(name="Kernel.cp"); ASSERT((conv#NIL)&(conv.fileType="cp"));
 f:=Files.dir.Old(loc,name,Files.shared); ASSERT(f#NIL); ASSERT(f.Length()>0); f.Close;
 INC(opens); NEW(v); RETURN v
END OldView;
PROCEDURE (h: TestHook) RegisterView(s: Views.View; loc: Files.Locator; name: Files.Name; conv: Converters.Converter);
BEGIN
 ASSERT((s#NIL)&(loc#NIL)&(name="test.witness"));
 ASSERT((conv#NIL)&(conv.fileType="witness")); loc.res:=0; INC(saves)
END RegisterView;
PROCEDURE (h: TestHook) Open(s: Views.View; title: ARRAY OF CHAR; loc: Files.Locator; name: Files.Name; conv: Converters.Converter;
 asTool,asAux,noResize,allowDuplicates,neverDirty: BOOLEAN);
BEGIN ASSERT(FALSE) END Open;
PROCEDURE (a: Action) Do;
BEGIN
 IF a.accepted THEN ASSERT((~a.cancel)&(a.loc#NIL)&(a.name="Kernel.cp")&(a.converterName="Test.Import"))
 ELSE ASSERT((a.cancel)&(a.loc=NIL)&(a.name=""))
 END;
 INC(actions)
END Do;

PROCEDURE [ccall] Respond(data: GLib.gpointer): GLib.gboolean;
VAR list,p: GLib.GList; dlg: Gtk.GtkFileChooserDialog; path: ARRAY 4096 OF CHAR;
BEGIN
 INC(ticks); dlg:=NIL; list:=Gtk.gtk_window_list_toplevels(); p:=list;
 WHILE (p#NIL)&(dlg=NIL) DO
  IF GObject.g_type_check_instance_is_a(p.data,Gtk.gtk_file_chooser_get_type())#0 THEN
   IF Gtk.gtk_widget_get_visible(SYSTEM.VAL(Gtk.GtkWidget,p.data))#0 THEN
    dlg:=SYSTEM.VAL(Gtk.GtkFileChooserDialog,p.data)
   END
  END;
  p:=p.next
 END;
 GLib.g_list_free(list);
 IF dlg#NIL THEN
  IF (answer=Gtk.GTK_RESPONSE_CANCEL) OR (ticks>100) THEN
   Gtk.gtk_dialog_response(dlg,Gtk.GTK_RESPONSE_CANCEL)
  ELSIF LinDialogChooser.SelectedPath(dlg,path) THEN
   IF path=expected THEN Gtk.gtk_dialog_response(dlg,answer) END
  END
 END;
 RETURN 1
END Respond;
PROCEDURE Start(response: INTEGER; IN filename: ARRAY OF CHAR): GLib.guint;
VAR loc: Files.Locator; n,i: INTEGER;
BEGIN
 loc:=Files.dir.This(""); Dialog.GetLocPath(loc,expected); ASSERT(loc.res=0);
 n:=LEN(expected$); expected[n]:="/"; INC(n);
 FOR i:=0 TO LEN(filename$)-1 DO expected[n+i]:=filename[i] END;
 expected[n+LEN(filename$)]:=0X;
 answer:=response; ticks:=0;
 RETURN GLib.g_timeout_add(100,SYSTEM.ADR(Respond),0)
END Start;
PROCEDURE TrapViewer;
BEGIN INC(traps) END TrapViewer;

PROCEDURE Run*;
VAR loc: Files.Locator; name: Files.Name; conv: Converters.Converter; v: Views.View;
 hook: TestHook; a: Action; id: GLib.guint; r: INTEGER; dlg: Gtk.GtkFileChooserDialog;
BEGIN
 traps:=0; Kernel.InstallTrapViewer(TrapViewer);
 dlg:=LinDialogChooser.CreateProtected(-1,"trap witness");
 Kernel.InstallTrapViewer(NIL); ASSERT((dlg=NIL)&(traps=1));
 Log.String("Chooser SafeAction construction recovery OK"); Log.Ln;
 LinDialogHooks.Install; NEW(hook); Views.SetViewHook(hook);
 Converters.Register("Test.Import","Test.Export","Test.Store","cp",{});
 Converters.Register("Test.Import","Test.Export","Test.Store","witness",{});
 loc:=Files.dir.This(""); name:="Kernel.cp";
 id:=Start(Gtk.GTK_RESPONSE_OK,name); v:=Views.Old(TRUE,loc,name,conv);
 ASSERT(GLib.g_source_remove(id)#0); ASSERT((v#NIL)&(opens=1));
 Kernel.Collect;
 loc:=Files.dir.This(""); name:="test.witness"; conv:=NIL;
 id:=Start(Gtk.GTK_RESPONSE_OK,name); Views.Register(v,TRUE,loc,name,conv,r);
 ASSERT(GLib.g_source_remove(id)#0); ASSERT((r=0)&(saves=1));
 loc:=Files.dir.This(""); name:="Kernel.cp";
 id:=Start(Gtk.GTK_RESPONSE_CANCEL,name); v:=Views.Old(TRUE,loc,name,conv);
 ASSERT(GLib.g_source_remove(id)#0); ASSERT((v=NIL)&(loc=NIL)&(name="")&(opens=1));
 Log.String("Views.GetSpecHook open, register, cancellation OK"); Log.Ln;
 NEW(a); id:=Start(Gtk.GTK_RESPONSE_CANCEL,"");
 Dialog.GetIntLocName("",NIL,a);
 ASSERT(GLib.g_source_remove(id)#0); ASSERT(actions=0);
 Kernel.Collect; Services.actionHook.Step; ASSERT(actions=1);
 NEW(a); a.accepted:=TRUE; a.name:="Kernel.cp"; a.title:="Native chooser action"; a.selectConverter:="Test.Import";
 id:=Start(Gtk.GTK_RESPONSE_OK,a.name); Dialog.GetIntLocName("",Files.dir.This(""),a);
 ASSERT(GLib.g_source_remove(id)#0); ASSERT(actions=1);
 Kernel.Collect; Services.actionHook.Step; ASSERT(actions=2);
 Dialog.platform:=Dialog.linux;
 id:=Start(Gtk.GTK_RESPONSE_CANCEL,"");
 StdCmds.OpenDialog; ASSERT(GLib.g_source_remove(id)#0);
 Services.actionHook.Step;
 Log.String("Original LinDialog framework hooks: Views open/register, deferred GetAction and StdCmds cancellation OK"); Log.Ln
END Run;
END NativeLinDialogHooks.
