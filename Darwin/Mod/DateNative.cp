MODULE DarwinDateNative ["libc"];
IMPORT SYSTEM;
TYPE
    tmDesc* = RECORD [untagged]
        tm_sec*,tm_min*,tm_hour*,tm_mday*,tm_mon*,tm_year*,tm_wday*,tm_yday*,tm_isdst*: INTEGER;
        alignPad*: INTEGER; (* explicit LP64 alignment after nine C ints *)
        tm_gmtoff*: LONGINT;
        tm_zone*: SYSTEM.ADDRESS
    END;
    tm* = POINTER TO tmDesc;
    time_t* = LONGINT;
    size_t* = LONGINT;
PROCEDURE [ccall] time* (result: SYSTEM.ADDRESS): time_t;
PROCEDURE [ccall] localtime* (value: SYSTEM.ADDRESS): tm;
PROCEDURE [ccall] gmtime* (value: SYSTEM.ADDRESS): tm;
PROCEDURE [ccall] strftime* (buf: SYSTEM.ADDRESS; size: size_t;
    IN format: ARRAY [untagged] OF SHORTCHAR; value: tm): size_t;
END DarwinDateNative.
