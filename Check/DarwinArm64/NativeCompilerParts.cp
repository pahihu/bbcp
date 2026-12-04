MODULE NativeCompilerParts;
IMPORT L:=DevCPLarm64, C:=DevCPCarm64, Files, S:=SYSTEM, Kernel;
VAR c: C.Code; label,i,j,word,res: INTEGER; x: BYTE; loc: Files.Locator; f: Files.File; w: Files.Writer;
BEGIN
 c:=C.New(128,16,16,16);
 label:=C.NewLabel(c); C.Jump(c,label);
 C.LoadConstant(c,32,0,99); C.Bind(c,label);
 C.LoadConstant(c,32,0,37); C.Emit(c,L.Return(L.lr));
 C.Resolve(c); ASSERT(C.Count(c)=4);
 ASSERT(L.Unsigned(C.WordAt(c,0))=14000002H);
 ASSERT(L.Unsigned(C.WordAt(c,2))=528004A0H);
 ASSERT(L.Unsigned(C.WordAt(c,3))=0D65F03C0L);
 Kernel.Collect;
 loc:=Files.dir.This("compiler-test"); f:=Files.dir.New(loc,Files.dontAsk); ASSERT(f#NIL); w:=f.NewWriter(NIL);
 FOR i:=0 TO C.Count(c)-1 DO
  word:=C.WordAt(c,i);
  FOR j:=0 TO 3 DO S.GET(S.ADR(word)+j,x); w.WriteByte(x) END
 END;
 f.Register("generated","bin",Files.dontAsk,res); ASSERT(res=0); f.Close
END NativeCompilerParts.
