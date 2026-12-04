MODULE NativeTextViews;
IMPORT NativeTestFonts, TextModels, TextRulers, TextSetters, TextViews,
 TextControllers, Documents, Stores, Files, Kernel, DevCompilerLog;
PROCEDURE Original*;
 VAR loc: Files.Locator; f,g: Files.File; s: Stores.Store; v: TextViews.View;
     t,edited: TextModels.Model; rd,other: TextModels.Reader; wr: TextModels.Writer;
     n,res,i: INTEGER; ch,ch2: CHAR;
BEGIN
 loc:=Files.dir.This(""); f:=Files.dir.Old(loc,"NativeOriginal.odc",Files.shared);
 ASSERT(f#NIL);
 Documents.ImportDocument(f,s); ASSERT(s IS TextViews.View);
 v:=s(TextViews.View); t:=v.ThisModel(); n:=t.Length(); ASSERT(n>100);
 rd:=t.NewReader(NIL); rd.SetPos(0); rd.ReadChar(ch); ASSERT(ch="M");
 wr:=t.NewWriter(NIL); wr.SetPos(0); wr.WriteChar("X");
 ASSERT(t.Length()=n+1); edited:=t;
 g:=Files.dir.New(loc,Files.dontAsk); ASSERT(g#NIL); Documents.ExportDocument(v,g);
 g.Register("NativeEdited","odc",Files.dontAsk,res); ASSERT(res=0); g.Close;
 g:=Files.dir.Old(loc,"NativeEdited.odc",Files.shared); ASSERT(g#NIL);
 Documents.ImportDocument(g,s); ASSERT(s IS TextViews.View);
 t:=s(TextViews.View).ThisModel(); ASSERT(t.Length()=n+1);
 rd:=t.NewReader(NIL); rd.SetPos(0); rd.ReadChar(ch); ASSERT(ch="X");
 rd.ReadChar(ch); ASSERT(ch="M");
 rd.SetPos(0); other:=edited.NewReader(NIL); other.SetPos(0);
 FOR i:=0 TO n DO rd.ReadChar(ch); other.ReadChar(ch2); ASSERT(ch=ch2) END;
 g.Close; f.Close;
 DevCompilerLog.String("Existing repository ODC opened, edited and reimported"); DevCompilerLog.Ln
END Original;
PROCEDURE Run*;
 VAR t: TextModels.Model; v: TextViews.View; c: TextControllers.Controller;
     d: Documents.Document; f: Files.File; s: Stores.Store;
     r: TextRulers.Ruler; a: TextModels.Attributes; setter: TextSetters.Setter;
     box: TextSetters.LineBox; beg,end,w,h: INTEGER;
BEGIN
 t:=TextModels.dir.NewFromString("hello world");
 DevCompilerLog.String("create text view"); DevCompilerLog.Ln;
 v:=TextViews.dir.New(t); ASSERT(v.ThisModel()=t);
 c:=v.ThisController()(TextControllers.Controller); ASSERT(c.ThisView()=v);
 v.PollDefaults(r,a); ASSERT((r#NIL)&(a#NIL));
 setter:=v.ThisSetter(); ASSERT(setter#NIL);
 DevCompilerLog.String("layout"); DevCompilerLog.Ln;
 setter.ConnectTo(t,r,10000000,TRUE);
 setter.GetLine(0,box); ASSERT(box.len=11);
 setter.GetBox(0,t.Length(),10000000,10000000,w,h); ASSERT((w>0)&(h>0));
 setter.ConnectTo(NIL,NIL,0,TRUE);
 DevCompilerLog.String("document"); DevCompilerLog.Ln;
 d:=Documents.dir.New(v,10000000,10000000); ASSERT(d.ThisView()=v);
 DevCompilerLog.String("selection"); DevCompilerLog.Ln;
 c.SetCaret(3); ASSERT(c.CaretPos()=3);
 c.SetSelection(1,4); c.GetSelection(beg,end); ASSERT((beg=1)&(end=4));
 DevCompilerLog.String("round trip"); DevCompilerLog.Ln;
 f:=Files.dir.Temp(); Documents.ExportDocument(d,f);
 Documents.ImportDocument(f,s); ASSERT(s IS TextViews.View);
 v:=s(TextViews.View); ASSERT(v.ThisModel().Length()=11);
 Kernel.Collect;
 DevCompilerLog.String("Native text view layout, selection and document round trip passed"); DevCompilerLog.Ln
END Run;
END NativeTextViews.
