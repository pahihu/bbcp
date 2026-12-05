MODULE DarwinGtkBridge ["bbcp-kernel"];
IMPORT SYSTEM;
PROCEDURE [ccall] ConnectExpose* ["bbcp_gtk_connect_expose"] (widget,callback: SYSTEM.ADDRESS): LONGINT;
PROCEDURE [ccall] ConnectKey* ["bbcp_gtk_connect_key"] (widget,callback: SYSTEM.ADDRESS): LONGINT;
PROCEDURE [ccall] KeyData* ["bbcp_gtk_key_data"] (event: SYSTEM.ADDRESS; VAR key,state: INTEGER): INTEGER;
END DarwinGtkBridge.
