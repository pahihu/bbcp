MODULE DarwinEnvNative ["libc"];
IMPORT SYSTEM;
TYPE CString* = POINTER TO ARRAY [untagged] OF SHORTCHAR;
PROCEDURE [ccall] GetEnv* ["getenv"] (key: SYSTEM.ADDRESS): CString;
END DarwinEnvNative.
