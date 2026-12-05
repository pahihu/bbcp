MODULE DarwinGtkDocumentNative ["gtk2"];
IMPORT SYSTEM;
PROCEDURE [ccall] DrawingAreaNew* ["gtk_drawing_area_new"] (): SYSTEM.ADDRESS;
PROCEDURE [ccall] GetWindow* ["gtk_widget_get_window"] (widget: SYSTEM.ADDRESS): SYSTEM.ADDRESS;
PROCEDURE [ccall] GetAllocation* ["gtk_widget_get_allocation"] (widget,allocation: SYSTEM.ADDRESS);
PROCEDURE [ccall] QueueDraw* ["gtk_widget_queue_draw"] (widget: SYSTEM.ADDRESS);
PROCEDURE [ccall] Resize* ["gtk_window_resize"] (widget: SYSTEM.ADDRESS; w,h: INTEGER);
PROCEDURE [ccall] Iteration* ["gtk_main_iteration_do"] (blocking: INTEGER): INTEGER;
END DarwinGtkDocumentNative.
