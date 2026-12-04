MODULE NativeDocuments;
IMPORT Views, Properties, Documents, Printing, Containers, Controllers,
       Converters, Mechanisms, Stores, Files, Kernel, DevCompilerLog;
TYPE TestView* = POINTER TO RECORD (Views.View)
  value: INTEGER
END;
PROCEDURE (v: TestView) Restore*(f: Views.Frame; l,t,r,b: INTEGER);
BEGIN END Restore;
PROCEDURE (v: TestView) CopyFromSimpleView-(source: Views.View);
BEGIN v.value := source(TestView).value END CopyFromSimpleView;
PROCEDURE (v: TestView) Internalize-(VAR rd: Stores.Reader);
 VAR ver: INTEGER;
BEGIN v.Internalize^(rd); IF rd.cancelled THEN RETURN END;
 rd.ReadVersion(0,0,ver); IF ~rd.cancelled THEN rd.ReadInt(v.value) END
END Internalize;
PROCEDURE (v: TestView) Externalize-(VAR wr: Stores.Writer);
BEGIN v.Externalize^(wr); wr.WriteVersion(0); wr.WriteInt(v.value) END Externalize;
PROCEDURE Run*;
 VAR a,b: TestView; v: Views.View; d: Documents.Document; s: Stores.Store;
     props,copy: Properties.Property; p: Properties.SizeProp; q: Properties.StdProp;
     f: Files.File; w,h: INTEGER;
BEGIN
 DevCompilerLog.String("start"); DevCompilerLog.Ln; NEW(a); a.value:=42;
 DevCompilerLog.String("copy view"); DevCompilerLog.Ln; b:=Views.CopyOf(a,Views.deep)(TestView); ASSERT((a#b)&(b.value=42));
 DevCompilerLog.String("queue"); DevCompilerLog.Ln; Views.Deposit(a); Views.Deposit(b); ASSERT(Views.Available()=2);
 Kernel.Collect; Views.Fetch(v); ASSERT(v=a); Views.Fetch(v); ASSERT(v=b);
 ASSERT(Views.Available()=0);
 DevCompilerLog.String("properties"); DevCompilerLog.Ln; NEW(p); NEW(q); p.width:=42; q.size:=12;
 props:=NIL; Properties.Insert(props,p); Properties.Insert(props,q);
 ASSERT(props.next#NIL); ASSERT(props.next.next=NIL);
 copy:=Properties.CopyOfList(props); ASSERT(copy#props); ASSERT(copy.next#props.next);
 w:=12; h:=16; Properties.GridConstraint(10,10,w,h); ASSERT((w=10)&(h=20));
 DevCompilerLog.String("new document"); DevCompilerLog.Ln; d:=Documents.dir.New(a,10000,20000); ASSERT(d#NIL); ASSERT(d.ThisView()=a);
 DevCompilerLog.String("export document"); DevCompilerLog.Ln; f:=Files.dir.Temp(); Documents.ExportDocument(d,f);
 Documents.ImportDocument(f,s); ASSERT(s IS TestView);
 ASSERT(s(TestView).value=42);
 Kernel.Collect;
 DevCompilerLog.String("Native view, property and document round-trip passed"); DevCompilerLog.Ln
END Run;
END NativeDocuments.
