MODULE DarwinGtkBridge ["bbcp-kernel"];
IMPORT SYSTEM;
PROCEDURE [ccall] ConnectExpose* ["bbcp_gtk_connect_expose"] (widget,callback: SYSTEM.ADDRESS): LONGINT;
END DarwinGtkBridge.
