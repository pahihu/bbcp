MODULE DarwinGLibNative ["glib2"];
IMPORT SYSTEM;
PROCEDURE [ccall] Free* ["g_free"] (p: SYSTEM.ADDRESS);
PROCEDURE [ccall] Utf16ToUtf8* ["g_utf16_to_utf8"] (s: SYSTEM.ADDRESS; n: LONGINT;
    read,written,error: SYSTEM.ADDRESS): SYSTEM.ADDRESS;
PROCEDURE [ccall] Utf8ToUtf16* ["g_utf8_to_utf16"] (s: SYSTEM.ADDRESS; n: LONGINT;
    read,written,error: SYSTEM.ADDRESS): SYSTEM.ADDRESS;
PROCEDURE [ccall] Sleep* ["g_usleep"] (microseconds: LONGINT);
END DarwinGLibNative.
