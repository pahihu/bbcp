MODULE DarwinGObjectNative ["gobject2"];
IMPORT SYSTEM;
(* gulong is 64 bits on both Darwin and Linux LP64. *)
PROCEDURE [ccall] Connect* ["g_signal_connect_data"] (instance,signal,callback,data,destroyData: SYSTEM.ADDRESS; flags: INTEGER): LONGINT;
PROCEDURE [ccall] Unref* ["g_object_unref"] (object: SYSTEM.ADDRESS);
END DarwinGObjectNative.
