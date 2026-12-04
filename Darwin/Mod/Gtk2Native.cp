MODULE DarwinGtk2Native ["gtk2"];
(* Minimal GTK2 bootstrap interface; opaque C pointers, no CP heap objects. *)
IMPORT SYSTEM;
PROCEDURE [ccall] InitCheck* ["gtk_init_check"] (argc,argv: SYSTEM.ADDRESS): INTEGER;
PROCEDURE [ccall] WindowNew* ["gtk_window_new"] (kind: INTEGER): SYSTEM.ADDRESS;
PROCEDURE [ccall] SetTitle* ["gtk_window_set_title"] (window,title: SYSTEM.ADDRESS);
PROCEDURE [ccall] SetDefaultSize* ["gtk_window_set_default_size"] (window: SYSTEM.ADDRESS; w,h: INTEGER);
PROCEDURE [ccall] ButtonNew* ["gtk_button_new_with_label"] (label: SYSTEM.ADDRESS): SYSTEM.ADDRESS;
PROCEDURE [ccall] Add* ["gtk_container_add"] (container,widget: SYSTEM.ADDRESS);
PROCEDURE [ccall] ShowAll* ["gtk_widget_show_all"] (widget: SYSTEM.ADDRESS);
PROCEDURE [ccall] Destroy* ["gtk_widget_destroy"] (widget: SYSTEM.ADDRESS);
PROCEDURE [ccall] Main* ["gtk_main"];
PROCEDURE [ccall] MainQuit* ["gtk_main_quit"];
END DarwinGtk2Native.
