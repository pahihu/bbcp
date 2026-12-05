MODULE DarwinLocatorNative ["libc"];
IMPORT SYSTEM;
PROCEDURE [ccall] GetCwd* ["getcwd"] (buf: SYSTEM.ADDRESS; size: LONGINT): SYSTEM.ADDRESS;
END DarwinLocatorNative.
