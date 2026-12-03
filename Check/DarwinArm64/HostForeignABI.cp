MODULE HostForeignABI ["bbcp-test"];
 IMPORT SYSTEM;
 PROCEDURE [ccall] Mix* ["mix"] (a,b,c,d,e,f,g,h: INTEGER; i: SHORTINT; j: INTEGER; k: LONGINT): LONGINT;
 PROCEDURE [ccall] Floats* ["floats"] (a,b,c,d,e,f,g,h,i: REAL; j: SHORTREAL): REAL;
 PROCEDURE [ccall] Address* ["identity"] (p: SYSTEM.ADDRESS): SYSTEM.ADDRESS;
 PROCEDURE [ccall] Byte* ["negative_byte"] (): BYTE;
END HostForeignABI.
