MODULE DevCompilerLog;
IMPORT S:=SYSTEM, Host:=DarwinKernelLib, Utf;
PROCEDURE String*(IN s: ARRAY OF CHAR);
BEGIN IF LEN(s)>0 THEN Host.String(S.ADR(s[0]),LEN(s)) END END String;
PROCEDURE ShortString*(IN s: ARRAY OF SHORTCHAR);
VAR buf: ARRAY 256 OF CHAR; res: INTEGER;
BEGIN Utf.Utf8ToString(s,buf,res); IF res=0 THEN String(buf) ELSE String("<invalid name>") END END ShortString;
PROCEDURE Char*(ch: CHAR);
VAR s: ARRAY 2 OF CHAR;
BEGIN s[0]:=ch; s[1]:=0X; String(s) END Char;
PROCEDURE Int*(n: INTEGER);
VAR s: ARRAY 16 OF CHAR; x: LONGINT; i,j: INTEGER;
BEGIN
 x:=n; IF x<0 THEN Char("-"); x:=-x END;
 i:=0;
 REPEAT s[i]:=CHR(SHORT(x MOD 10)+ORD("0")); INC(i); x:=x DIV 10 UNTIL x=0;
 FOR j:=i-1 TO 0 BY -1 DO Char(s[j]) END
END Int;
PROCEDURE Ln*;
BEGIN Host.Ln END Ln;
END DevCompilerLog.
