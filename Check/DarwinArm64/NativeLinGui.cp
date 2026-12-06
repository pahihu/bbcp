MODULE NativeLinGui;
IMPORT SYSTEM, LinGui, Gtk:=LinGtk2Gtk, GLib:=LinGtk2GLib,
    GObject:=LinGtk2GObject, Log:=DevCompilerLog;
VAR response: INTEGER; seen: BOOLEAN;
PROCEDURE [ccall] Respond(data: GLib.gpointer): GLib.gboolean;
VAR list,p,children,q: GLib.GList; dlg: Gtk.GtkMessageDialog;
    title,msg: Gtk.PString; found: BOOLEAN;
BEGIN
    list:=Gtk.gtk_window_list_toplevels(); p:=list; dlg:=NIL;
    WHILE (p#NIL)&(dlg=NIL) DO
        IF (GObject.g_type_check_instance_is_a(p.data,Gtk.gtk_message_dialog_get_type())#0)&
            (Gtk.gtk_widget_get_visible(SYSTEM.VAL(Gtk.GtkWidget,p.data))#0) THEN
            dlg:=SYSTEM.VAL(Gtk.GtkMessageDialog,p.data)
        END;
        p:=p.next
    END;
    GLib.g_list_free(list);
    IF dlg#NIL THEN
        title:=Gtk.gtk_window_get_title(dlg); ASSERT((title#NIL)&(title$="Startup witness"));
        children:=Gtk.gtk_container_get_children(SYSTEM.VAL(Gtk.GtkContainer,Gtk.gtk_message_dialog_get_message_area(dlg)));
        q:=children; found:=FALSE;
        WHILE q#NIL DO
            IF GObject.g_type_check_instance_is_a(q.data,Gtk.gtk_label_get_type())#0 THEN
                msg:=Gtk.gtk_label_get_text(SYSTEM.VAL(Gtk.GtkLabel,q.data));
                IF (msg#NIL)&(msg$="100% <literal> & text") THEN found:=TRUE END
            END;
            q:=q.next
        END;
        GLib.g_list_free(children); ASSERT(found);
        seen:=TRUE; Gtk.gtk_dialog_response(dlg,response)
    END;
    RETURN 1
END Respond;
PROCEDURE Ask(form: SET; answer,expected: INTEGER);
VAR id: GLib.guint; r: INTEGER;
BEGIN
    response:=answer; seen:=FALSE;
    id:=GLib.g_timeout_add(100,SYSTEM.ADR(Respond),0);
    r:=LinGui.MessageBox("Startup witness","100% <literal> & text",form);
    ASSERT(GLib.g_source_remove(id)#0); ASSERT(seen&(r=expected))
END Ask;
PROCEDURE Run*;
BEGIN
    ASSERT(LinGui.Init()); ASSERT(LinGui.Init()); ASSERT(LinGui.ready);
    LinGui.Beep;
    Ask({0},Gtk.GTK_RESPONSE_OK,0);
    Ask({0,1},Gtk.GTK_RESPONSE_CANCEL,1);
    Ask({4,5},Gtk.GTK_RESPONSE_YES,4);
    Ask({4,5},Gtk.GTK_RESPONSE_NO,5);
    Ask({},Gtk.GTK_RESPONSE_CLOSE,-1);
    Log.String("Original LinGui: GTK initialization, literal message, title and response mapping OK"); Log.Ln
END Run;
END NativeLinGui.
