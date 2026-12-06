MODULE DarwinProcessNative ["libc"];
IMPORT SYSTEM;
PROCEDURE [ccall] Uname* ["uname"] (buffer: SYSTEM.ADDRESS): INTEGER;
END DarwinProcessNative.
