MODULE NativeLinDialogMessages;
IMPORT SYSTEM, Kernel, Files, Dialog, Views, Docs:=Documents, Windows, Ports,
 Fonts, StdCmds, LinBackends, LinDialogMessages, LinDialog,
 Gtk:=LinGtk2Gtk, GObject:=LinGtk2GObject, GLib:=LinGtk2GLib, Log:=DevCompilerLog;
TYPE TestView = POINTER TO RECORD (Views.View) END;
VAR response,ticks,seen: INTEGER; kind: SYSTEM.ADDRESS; buttons: SET;
    expected: ARRAY 256 OF SHORTCHAR; status: ARRAY 256 OF CHAR;
PROCEDURE (v: TestView) Restore(f: Views.Frame; l,t,r,b: INTEGER);
BEGIN END Restore;
PROCEDURE Status(IN line: ARRAY OF CHAR);
BEGIN status:=line$ END Status;
PROCEDURE InspectText(dlg: Gtk.GtkMessageDialog);
VAR list,p: GLib.GList; raw: Gtk.PString; found: BOOLEAN;
BEGIN
 list:=Gtk.gtk_container_get_children(SYSTEM.VAL(Gtk.GtkContainer,Gtk.gtk_message_dialog_get_message_area(dlg)));
 p:=list; found:=FALSE;
 WHILE p#NIL DO
  IF GObject.g_type_check_instance_is_a(p.data,Gtk.gtk_label_get_type())#0 THEN
   raw:=Gtk.gtk_label_get_text(SYSTEM.VAL(Gtk.GtkLabel,p.data));
   IF (raw#NIL)&(raw$=expected$) THEN found:=TRUE END
  END;
  p:=p.next
 END;
 GLib.g_list_free(list); ASSERT(found)
END InspectText;
PROCEDURE [ccall] Respond(data: GLib.gpointer): GLib.gboolean;
VAR list,p: GLib.GList; dlg: Gtk.GtkDialog; b: Gtk.GtkWidget;
BEGIN
 INC(ticks); dlg:=NIL; list:=Gtk.gtk_window_list_toplevels(); p:=list;
 WHILE (p#NIL)&(dlg=NIL) DO
  IF GObject.g_type_check_instance_is_a(p.data,kind)#0 THEN
   IF Gtk.gtk_widget_get_visible(SYSTEM.VAL(Gtk.GtkWidget,p.data))#0 THEN dlg:=SYSTEM.VAL(Gtk.GtkDialog,p.data) END
  END;
  p:=p.next
 END;
 GLib.g_list_free(list);
 IF dlg#NIL THEN
  IF kind=Gtk.gtk_message_dialog_get_type() THEN
   IF expected#"" THEN InspectText(SYSTEM.VAL(Gtk.GtkMessageDialog,dlg)) END;
   IF Dialog.ok IN buttons THEN b:=Gtk.gtk_dialog_get_widget_for_response(dlg,Gtk.GTK_RESPONSE_OK); ASSERT(b#NIL) END;
   IF Dialog.yes IN buttons THEN b:=Gtk.gtk_dialog_get_widget_for_response(dlg,Gtk.GTK_RESPONSE_YES); ASSERT(b#NIL) END;
   IF Dialog.no IN buttons THEN b:=Gtk.gtk_dialog_get_widget_for_response(dlg,Gtk.GTK_RESPONSE_NO); ASSERT(b#NIL) END;
   IF Dialog.cancel IN buttons THEN b:=Gtk.gtk_dialog_get_widget_for_response(dlg,Gtk.GTK_RESPONSE_CANCEL); ASSERT(b#NIL) END
  END;
  INC(seen); Gtk.gtk_dialog_response(dlg,response)
 END;
 RETURN 1
END Respond;
PROCEDURE Start(type: SYSTEM.ADDRESS; answer: INTEGER; form: SET; IN text: ARRAY OF SHORTCHAR): GLib.guint;
BEGIN
 kind:=type; response:=answer; buttons:=form; expected:=text$; seen:=0; ticks:=0;
 RETURN GLib.g_timeout_add(100,SYSTEM.ADR(Respond),0)
END Start;
PROCEDURE Finish(id: GLib.guint);
BEGIN ASSERT(GLib.g_source_remove(id)#0); ASSERT(seen>0) END Finish;
PROCEDURE Ask(form: SET; answer,result: INTEGER);
VAR id: GLib.guint; r: INTEGER;
BEGIN
 id:=Start(Gtk.gtk_message_dialog_get_type(),answer,form,"Confirm 100% <literal> & text");
 Dialog.GetOK("Confirm ^0","100% <literal> & text","","",form,r);
 Finish(id); ASSERT(r=result)
END Ask;
PROCEDURE Run*;
VAR id: GLib.guint; r,c,sz,weight: INTEGER; set: BOOLEAN; style: SET; face: Fonts.Typeface;
 v: TestView; doc: Docs.Document; w: Windows.Window; cancelled,deferred: BOOLEAN;
BEGIN
 LinDialog.Init; ASSERT(Dialog.platform=Dialog.linux); Dialog.Beep; LinDialogMessages.SetStatusSink(Status);
 Dialog.ShowParamStatus("status ^0","ready","",""); ASSERT(status="status ready");
 Log.String("Message literal markup and parameters"); Log.Ln;
 id:=Start(Gtk.gtk_message_dialog_get_type(),Gtk.GTK_RESPONSE_OK,{Dialog.ok},"Message 100% <literal> & text");
 Dialog.ShowParamMsg("Message ^0","100% <literal> & text","",""); Finish(id);
 Ask({Dialog.ok},Gtk.GTK_RESPONSE_OK,Dialog.ok);
 Ask({Dialog.ok,Dialog.cancel},Gtk.GTK_RESPONSE_CANCEL,Dialog.cancel);
 Ask({Dialog.yes,Dialog.no},Gtk.GTK_RESPONSE_YES,Dialog.yes);
 Ask({Dialog.yes,Dialog.no},Gtk.GTK_RESPONSE_NO,Dialog.no);
 Ask({Dialog.yes,Dialog.no,Dialog.cancel},Gtk.GTK_RESPONSE_CANCEL,Dialog.cancel);
 Ask({Dialog.yes,Dialog.no,Dialog.cancel},Gtk.GTK_RESPONSE_DELETE_EVENT,Dialog.cancel);
 Log.String("Original Dialog.Show/GetOK responses OK"); Log.Ln;
 NEW(v); doc:=Docs.dir.New(v,160*Ports.point,120*Ports.point);
 w:=Windows.dir.New(); Windows.dir.Open(w,doc,{},"Dirty witness",NIL,"",NIL);
 id:=Start(Gtk.gtk_message_dialog_get_type(),Gtk.GTK_RESPONSE_YES,{Dialog.yes,Dialog.no,Dialog.cancel},"");
 StdCmds.stdDirtyHook(w,r); Finish(id); ASSERT(r=StdCmds.save);
 id:=Start(Gtk.gtk_message_dialog_get_type(),Gtk.GTK_RESPONSE_NO,{Dialog.yes,Dialog.no,Dialog.cancel},"");
 StdCmds.stdDirtyHook(w,r); Finish(id); ASSERT(r=StdCmds.close);
 w.seq.SetDirty(TRUE);
 id:=Start(Gtk.gtk_message_dialog_get_type(),Gtk.GTK_RESPONSE_CANCEL,{Dialog.yes,Dialog.no,Dialog.cancel},"");
 StdCmds.GuardedClose(w,cancelled,deferred); Finish(id); ASSERT(cancelled&~deferred); ASSERT(w.seq.Dirty());
 id:=Start(Gtk.gtk_message_dialog_get_type(),Gtk.GTK_RESPONSE_NO,{Dialog.yes,Dialog.no,Dialog.cancel},"");
 StdCmds.GuardedClose(w,cancelled,deferred); Finish(id); ASSERT(~cancelled&~deferred);
 Log.String("Original StdCmds dirty confirmation and guarded close OK"); Log.Ln;
 c:=Ports.RGBColor(17,34,51);
 id:=Start(Gtk.gtk_color_selection_dialog_get_type(),Gtk.GTK_RESPONSE_OK,{},"");
 Dialog.GetColor(c,r,set); Finish(id); ASSERT(set&(r=c));
 id:=Start(Gtk.gtk_color_selection_dialog_get_type(),Gtk.GTK_RESPONSE_CANCEL,{},"");
 Dialog.GetColor(c,r,set); Finish(id); ASSERT(~set&(r=c));
 Log.String("Original Dialog.GetColor OK"); Log.Ln;
 face:="Sans"; sz:=12*Fonts.point; weight:=Fonts.normal; style:={};
 id:=Start(Gtk.gtk_font_selection_dialog_get_type(),Gtk.GTK_RESPONSE_OK,{},"");
 Dialog.GetFont(FALSE,face,sz,c,weight,style,set,"Choose font"); Finish(id);
 ASSERT(set&(face#"")&(sz>0));
 id:=Start(Gtk.gtk_font_selection_dialog_get_type(),Gtk.GTK_RESPONSE_CANCEL,{},"");
 Dialog.GetFont(FALSE,face,sz,c,weight,style,set,"Choose font"); Finish(id); ASSERT(~set);
 Kernel.Collect;
 Log.String("Original LinDialog message, confirmation, dirty-close, color and font hooks OK"); Log.Ln
END Run;
END NativeLinDialogMessages.
