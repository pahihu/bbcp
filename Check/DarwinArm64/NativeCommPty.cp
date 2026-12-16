MODULE NativeCommPty ["libc"];
(* Pseudo-terminal master side for the CommV24 regression. *)
IMPORT SYSTEM;
TYPE PtrSTR* = POINTER [untagged] TO ARRAY [untagged] OF SHORTCHAR;
PROCEDURE [ccall] posix_openpt* (flags: INTEGER): INTEGER;
PROCEDURE [ccall] grantpt* (fd: INTEGER): INTEGER;
PROCEDURE [ccall] unlockpt* (fd: INTEGER): INTEGER;
PROCEDURE [ccall] ptsname* (fd: INTEGER): PtrSTR;
PROCEDURE [ccall] read* (fd: INTEGER; buf: SYSTEM.ADDRESS; n: LONGINT): LONGINT;
PROCEDURE [ccall] write* (fd: INTEGER; buf: SYSTEM.ADDRESS; n: LONGINT): LONGINT;
PROCEDURE [ccall] close* (fd: INTEGER): INTEGER;
END NativeCommPty.
