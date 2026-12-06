MODULE DarwinConsoleNative ["libc"];
IMPORT SYSTEM;
TYPE Stream* = SYSTEM.ADDRESS;
PROCEDURE [ccall] Dup* ["dup"] (fd: INTEGER): INTEGER;
PROCEDURE [ccall] CloseFd* ["close"] (fd: INTEGER): INTEGER;
PROCEDURE [ccall] Open* ["fdopen"] (fd: INTEGER; mode: SYSTEM.ADDRESS): Stream;
PROCEDURE [ccall] Close* ["fclose"] (stream: Stream): INTEGER;
PROCEDURE [ccall] GetLine* ["fgets"] (buffer: SYSTEM.ADDRESS; capacity: INTEGER; stream: Stream): SYSTEM.ADDRESS;
PROCEDURE [ccall] Put* ["fwrite"] (buffer: SYSTEM.ADDRESS; size,count: LONGINT; stream: Stream): LONGINT;
PROCEDURE [ccall] Flush* ["fflush"] (stream: Stream): INTEGER;
END DarwinConsoleNative.
