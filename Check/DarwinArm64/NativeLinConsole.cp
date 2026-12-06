MODULE NativeLinConsole;
IMPORT Console, LinConsole, Kernel;
PROCEDURE Run*;
VAR s: ARRAY 256 OF CHAR; long: ARRAY 90 OF CHAR; i: INTEGER;
BEGIN
    Console.ReadLn(s); ASSERT(s[22]=0AX); s[22]:=0X; ASSERT(s="árvíztűrő tükörfúrógép"); s[22]:=0AX;
    Console.WriteStr(s);
    Console.ReadLn(s); ASSERT(s[14]=0AX); s[14]:=0X; ASSERT(s="100% <literal>"); s[14]:=0AX;
    Console.WriteStr(s);
    Console.ReadLn(s); ASSERT(s="last line");
    Console.WriteStr(s); Console.WriteLn;
    Console.ReadLn(s); ASSERT(s="");
    FOR i:=0 TO 88 DO long[i]:=20ACX END; long[89]:=0X;
    Console.WriteStr(long); Console.WriteLn;
    Kernel.Collect;
    Console.WriteChar(0151X); Console.WriteChar(0AX);
    Console.WriteStr("LinConsole OK"); Console.WriteLn
END Run;
END NativeLinConsole.
