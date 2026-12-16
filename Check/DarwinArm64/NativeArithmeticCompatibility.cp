MODULE NativeArithmeticCompatibility;
IMPORT SYSTEM, Kernel, DarwinPlatformHooks, V:=DevCPVarm64, Log:=DevCompilerLog;
VAR command: Kernel.Command; reports, number: INTEGER;
PROCEDURE Viewer;
VAR pc,sp,fp,value: SYSTEM.ADDRESS; recursive: BOOLEAN;
BEGIN DarwinPlatformHooks.GetTrapInfo(pc,sp,fp,number,value,recursive); INC(reports) END Viewer;
PROCEDURE Call(a,b,c: SYSTEM.ADDRESS);
BEGIN command() END Call;
PROCEDURE Test(IN name,proc: ARRAY OF CHAR; expected: INTEGER);
VAR m: Kernel.Module;
BEGIN
 m:=Kernel.ThisMod(name); ASSERT(m#NIL); command:=Kernel.ThisCommand(m,proc); ASSERT(command#NIL);
 reports:=0; number:=0;
 Kernel.InstallTrapViewer(Viewer); Kernel.Try(Call,0,0,0); Kernel.InstallTrapViewer(NIL);
 IF expected=0 THEN ASSERT(reports=0) ELSE ASSERT((reports=1)&(number=expected)) END
END Test;
PROCEDURE Run*;
VAR source: ARRAY 2048 OF CHAR;
BEGIN
 source:="MODULE NativeCompatTarget; VAR n: INTEGER; b: BYTE; a: ARRAY 2 OF INTEGER; PROCEDURE Check*; BEGIN n:=255; b:=SHORT(SHORT(n)); ASSERT(b=-1); n:=MAX(INTEGER); INC(n); ASSERT(n=MIN(INTEGER)); n:=65536; n:=n*n; ASSERT(n=0); n:=MIN(INTEGER); n:=-n; ASSERT(n=MIN(INTEGER)); n:=40000000H; n:=ASH(n,1); ASSERT(n=MIN(INTEGER)) END Check; PROCEDURE Bounds*; BEGIN n:=2; a[n]:=1 END Bounds; END NativeCompatTarget.";
 ASSERT(V.CompileTextOptions(source,LEN(source$),V.editorOptions));
 Test("NativeCompatTarget","Check",0); Test("NativeCompatTarget","Bounds",135);
 source:="MODULE NativeStrictTarget; VAR n: INTEGER; b: BYTE; PROCEDURE Narrow*; BEGIN n:=255; b:=SHORT(SHORT(n)) END Narrow; PROCEDURE Overflow*; BEGIN n:=MAX(INTEGER); INC(n) END Overflow; END NativeStrictTarget.";
 ASSERT(V.CompileTextOptions(source,LEN(source$),V.defaultOptions));
 Test("NativeStrictTarget","Narrow",134); Test("NativeStrictTarget","Overflow",138);
 Log.String("BlackBox integer compatibility, strict arithmetic and retained bounds checks OK"); Log.Ln
END Run;
END NativeArithmeticCompatibility.
