MODULE NativeTextModels;
IMPORT NativeTestFonts, TextModels, Stores, Files, Kernel, DevCompilerLog;
PROCEDURE Check(t: TextModels.Model; IN expected: ARRAY OF CHAR);
 VAR rd: TextModels.Reader; i: INTEGER; ch: CHAR;
BEGIN
 ASSERT(t.Length()=LEN(expected$));
 rd:=t.NewReader(NIL); rd.SetPos(0);
 FOR i:=0 TO t.Length()-1 DO rd.ReadChar(ch); ASSERT(ch=expected[i]) END
END Check;
PROCEDURE Run*;
 VAR a,b,c: TextModels.Model; wr: TextModels.Writer; f: Files.File;
     sw: Stores.Writer; sr: Stores.Reader; s: Stores.Store; expected: ARRAY 8 OF CHAR;
BEGIN
 a:=TextModels.dir.NewFromString("abc");
 DevCompilerLog.String("read abc"); DevCompilerLog.Ln; Check(a,"abc");
 DevCompilerLog.String("write wide"); DevCompilerLog.Ln; wr:=a.NewWriter(NIL); wr.SetPos(1); wr.WriteChar(03A9X);
 expected:="a bc"; expected[1]:=03A9X; Check(a,expected);
 DevCompilerLog.String("insert copy"); DevCompilerLog.Ln; b:=TextModels.dir.NewFromString("XY"); a.InsertCopy(2,b,0,2);
 expected:="a XYbc"; expected[1]:=03A9X; Check(a,expected); Check(b,"XY");
 DevCompilerLog.String("delete"); DevCompilerLog.Ln; a.Delete(1,4); Check(a,"abc");
 DevCompilerLog.String("append"); DevCompilerLog.Ln; wr:=a.NewWriter(wr); wr.SetPos(a.Length()); wr.WriteChar(04E2DX);
 wr.WriteChar(0E9X); expected:="abc  "; expected[3]:=04E2DX; expected[4]:=0E9X; Check(a,expected);
 DevCompilerLog.String("clone"); DevCompilerLog.Ln; c:=TextModels.CloneOf(a); ASSERT(c.Length()=0); c:=Stores.CopyOf(a)(TextModels.Model); Check(c,expected);
 DevCompilerLog.String("collect"); DevCompilerLog.Ln; Kernel.Collect; Check(a,expected); Check(c,expected);
 DevCompilerLog.String("serialize"); DevCompilerLog.Ln; f:=Files.dir.Temp(); sw.ConnectTo(f); sw.WriteStore(a); sw.ConnectTo(NIL);
 DevCompilerLog.String("deserialize"); DevCompilerLog.Ln; sr.ConnectTo(f); sr.ReadStore(s); ASSERT(s IS TextModels.Model); c:=s(TextModels.Model);
 Check(c,expected); Kernel.Collect; Check(c,expected);
 DevCompilerLog.String("Native text model editing, clone and serialization passed"); DevCompilerLog.Ln
END Run;
END NativeTextModels.
