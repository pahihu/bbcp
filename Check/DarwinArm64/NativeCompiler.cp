MODULE NativeCompiler;
IMPORT S:=SYSTEM, V:=DevCPVarm64, Kernel, Files;
TYPE AnswerProc=PROCEDURE(): INTEGER;
VAR m: Kernel.Module; o: Kernel.Object; answer: AnswerProc; result: INTEGER;
BEGIN
 V.CompileOCF("Parsed.cp");
 Kernel.Collect;
 m:=Kernel.ThisMod("NativeParsed"); ASSERT(m#NIL);
 o:=Kernel.ThisObject(m,"Answer"); ASSERT(o#NIL);
 answer:=S.VAL(AnswerProc,m.procBase+o.offs); ASSERT(answer()=37);
 V.CompileOCF("NativeDep.cp");
 V.CompileOCF("NativeDyn.cp");
 Kernel.Collect;
 m:=Kernel.ThisMod("NativeDyn"); ASSERT(m#NIL);
 o:=Kernel.ThisObject(m,"result"); ASSERT(o#NIL);
 S.GET(m.varBase+o.offs,result); ASSERT(result=37)
END NativeCompiler.
