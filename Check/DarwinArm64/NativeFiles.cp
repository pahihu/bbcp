MODULE NativeFiles;
IMPORT Files, Kernel;
VAR done*: INTEGER;
PROCEDURE Abandon(loc: Files.Locator);
VAR f: Files.File; w: Files.Writer;
BEGIN
 f:=Files.dir.New(loc,Files.dontAsk); ASSERT(f#NIL); w:=f.NewWriter(NIL); w.WriteByte(77)
END Abandon;
PROCEDURE Run*;
VAR loc,sub: Files.Locator; f,g,t: Files.File; r,s: Files.Reader; w,z: Files.Writer;
 filename: Files.Name; data: ARRAY 8 OF BYTE; x: BYTE; res: INTEGER; fi: Files.FileInfo; li: Files.LocInfo; found: BOOLEAN;
BEGIN
 Files.dir.GetFileName("file.ext","bin",filename); ASSERT(filename="file.ext");
 Files.dir.GetFileName("file.","bin",filename); ASSERT(filename="file.bin");
 loc:=Files.dir.This("files-test"); sub:=loc.This("child");
 f:=Files.dir.New(sub,Files.dontAsk); ASSERT((f#NIL)&(sub.res=0),101);
 f.Close;
 f:=Files.dir.New(loc,Files.dontAsk); ASSERT(f#NIL,102);
 w:=f.NewWriter(NIL); data[0]:=1; data[1]:=2; data[2]:=3; data[3]:=4;
 w.WriteBytes(data,0,4); ASSERT((w.Pos()=4)&(f.Length()=4),103);
 z:=f.NewWriter(NIL); ASSERT(z.Pos()=4,104);
 z.WriteByte(5); ASSERT((w.Pos()=4)&(z.Pos()=5),105);
 w.SetPos(1); w.WriteByte(9); ASSERT(f.Length()=5,106);
 ASSERT(f.NewWriter(w)=w,107); ASSERT(w.Pos()=2,108);
 r:=f.NewReader(NIL); s:=f.NewReader(NIL); r.ReadByte(x); ASSERT(x=1,109);
 r.ReadByte(x); ASSERT((x=9)&(s.Pos()=0),110);
 r.ReadBytes(data,2,5); ASSERT(r.eof & (r.Pos()=5),111);
 ASSERT((data[2]=3)&(data[3]=4)&(data[4]=5),112);
 r.SetPos(0); ASSERT(~r.eof,113);
 f.Flush;
 f.Register("sample","bin",Files.dontAsk,res); ASSERT(res=0,114); f.Close;
 g:=Files.dir.Old(loc,"sample.bin",Files.shared); ASSERT(g#NIL,115);
 ASSERT((g.Length()=5)&(g.type="bin"),116);
 f:=Files.dir.Old(loc,"sample.bin",Files.exclusive); ASSERT((f=NIL)&(loc.res#0),117);
 g.Close;
 f:=Files.dir.Old(loc,"sample.bin",Files.exclusive); ASSERT(f#NIL,118);
 w:=f.NewWriter(NIL); ASSERT(w.Pos()=5,119); w.WriteByte(6); f.Close;
 f:=Files.dir.New(loc,Files.dontAsk); ASSERT(f#NIL,120);
 w:=f.NewWriter(NIL); w.WriteByte(99); f.Register("sample","bin",Files.ask,res); ASSERT(res=0,121);
 f.Close;
 g:=Files.dir.Old(loc,"sample.bin",Files.shared); ASSERT((g#NIL)&(g.Length()=1),122); r:=g.NewReader(NIL); r.ReadByte(x); ASSERT(x=99);
 g.Close;
 ASSERT(Files.dir.SameFile(loc,"sample.bin",loc,"./sample.bin"),123);
 fi:=Files.dir.FileList(loc); found:=FALSE;
 WHILE fi#NIL DO
  IF fi.name="sample.bin" THEN ASSERT((fi.length=1)&(fi.type="bin")&(fi.modified.year>=2020),124); found:=TRUE END;
  fi:=fi.next
 END;
 ASSERT(found&(loc.res=0),125);
 li:=Files.dir.LocList(loc); found:=FALSE;
 WHILE li#NIL DO IF li.name="child" THEN found:=TRUE END; li:=li.next END;
 ASSERT(found&(loc.res=0),126);
 Files.dir.Rename(loc,"sample.bin","renamed.bin",Files.dontAsk); ASSERT(loc.res=0,127);
 g:=Files.dir.Old(loc,"sample.bin",Files.shared); ASSERT(g=NIL,28);
 g:=Files.dir.Old(loc,"renamed.bin",Files.shared); ASSERT((g#NIL)&(g.Length()=1),29); g.Close;
 Files.dir.Delete(loc,"renamed.bin"); ASSERT(loc.res=0,30);
 t:=Files.dir.Temp(); ASSERT(t#NIL,31); w:=t.NewWriter(NIL); w.WriteByte(42);
 r:=t.NewReader(NIL); r.ReadByte(x); ASSERT(x=42,32); t.Close;
 (* Retrying with the same locator after a missing file must succeed. *)
 f:=Files.dir.New(loc,Files.dontAsk); ASSERT(f#NIL,33);
 f.Register("empty","",Files.dontAsk,res); ASSERT(res=0,34);
 g:=Files.dir.Old(loc,"empty",Files.shared); ASSERT((g#NIL)&(g.Length()=0),35); g.Close;
 Files.dir.Delete(loc,"empty"); ASSERT(loc.res=0,36);
 f:=Files.dir.New(loc,Files.dontAsk); ASSERT(f#NIL);
 w:=f.NewWriter(NIL); w.WriteByte(10); f.Register("árvíz","bin",Files.dontAsk,res); ASSERT(res=0);
 f:=Files.dir.New(loc,Files.dontAsk); ASSERT(f#NIL);
 w:=f.NewWriter(NIL); w.WriteByte(11); f.Register("árvíz","bin",Files.dontAsk,res); ASSERT(res=0);
 g:=Files.dir.Old(loc,"árvíz.bin",Files.shared); ASSERT((g#NIL)&(g.Length()=1)); r:=g.NewReader(NIL); r.ReadByte(x); ASSERT(x=11); g.Close;
 Files.dir.Delete(loc,"árvíz.bin"); ASSERT(loc.res=0);
 Abandon(loc); Kernel.Collect; Kernel.Collect; Kernel.Collect;
 done:=1
END Run;
BEGIN Run
END NativeFiles.
