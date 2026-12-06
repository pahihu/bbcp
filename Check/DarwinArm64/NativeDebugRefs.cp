MODULE NativeDebugRefs;
IMPORT S := SYSTEM, Kernel, V := DevCPVarm64, Log := DevCompilerLog, Strings;
CONST source = "MODULE NativeDebugTarget; PROCEDURE Crash*; BEGIN HALT(77) END Crash; END NativeDebugTarget.";
PROCEDURE Run*;
 VAR m: Kernel.Module; ref: S.ADDRESS; name: Kernel.Utf8Name;
     limit, start, i, w, expected: INTEGER; found: BOOLEAN; text: ARRAY 128 OF CHAR;
BEGIN
 text:=source; ASSERT(V.CompileTextChecked(text,LEN(text$)));
 m:=Kernel.ThisMod("NativeDebugTarget"); ASSERT(m#NIL);
 Strings.Find(source,"HALT",0,expected); ASSERT(expected>=0);
 ref:=m.refs; Kernel.GetRefProc(ref,limit,name); ASSERT((limit>0)&(name="BEGIN"));
 start:=limit; Kernel.GetRefProc(ref,limit,name); ASSERT((limit>start)&(name="Crash"));
 i:=start; found:=FALSE;
 WHILE i<limit DO
  S.GET(m.code+i,w);
  IF w=0D42009A0H THEN
   ASSERT(Kernel.SourcePos(m,i)=expected); found:=TRUE
  END;
  INC(i,4)
 END;
 ASSERT(found); Kernel.GetRefProc(ref,limit,name); ASSERT(limit=0);
 Log.String("Debug refs: loaded ARM64 OCF procedure boundaries and HALT source position OK"); Log.Ln
END Run;
END NativeDebugRefs.
