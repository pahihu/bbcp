MODULE NativeStores;
IMPORT SYSTEM, Files, Stores, Models, Math, Kernel, DevCompilerLog;
TYPE Word = ARRAY 8 OF BYTE;
     Node* = POINTER TO RECORD (Models.Model)
       value: REAL; next: Node
     END;
     Change = POINTER TO RECORD (Stores.Operation)
       node: Node
     END;
PROCEDURE (op: Change) Do;
BEGIN op.node.value:=op.node.value+1.0 END Do;
PROCEDURE (n: Node) CopyFrom- (source: Stores.Store);
 VAR other: Node;
BEGIN
 other:=source(Node); n.value:=other.value;
 IF other.next#NIL THEN n.next:=Stores.CopyOf(other.next)(Node) END
END CopyFrom;
PROCEDURE (n: Node) Externalize- (VAR wr: Stores.Writer);
BEGIN
 n.Externalize^(wr); wr.WriteVersion(0); wr.WriteReal(n.value); wr.WriteStore(n.next)
END Externalize;
PROCEDURE (n: Node) Internalize- (VAR rd: Stores.Reader);
 VAR v: INTEGER; p: Stores.Store;
BEGIN
 n.Internalize^(rd); IF rd.cancelled THEN RETURN END;
 rd.ReadVersion(0,0,v); IF rd.cancelled THEN RETURN END;
 rd.ReadReal(n.value); rd.ReadStore(p);
 IF p # NIL THEN n.next:=p(Node) ELSE n.next:=NIL END
END Internalize;
PROCEDURE Bits(x: REAL): LONGINT;
BEGIN RETURN SYSTEM.VAL(LONGINT,x) END Bits;
PROCEDURE Cast*;
 VAR a: Word; x,y: REAL; w: LONGINT;
BEGIN
 x:=Math.Real(-1.5,MAX(INTEGER)); a:=SYSTEM.VAL(Word,x);
 ASSERT(a[7]=-1); ASSERT(a[6]=-8);
 y:=SYSTEM.VAL(REAL,a); ASSERT(Bits(x)=Bits(y));
 w:=SYSTEM.VAL(LONGINT,a); ASSERT(w=Bits(x));
 a:=SYSTEM.VAL(Word,Math.CopySign(0.0,-1.0));
 y:=SYSTEM.VAL(REAL,a); ASSERT(Math.SignBit(y)&(y=0.0));
 DevCompilerLog.String("Aggregate SYSTEM.VAL exact bits passed"); DevCompilerLog.Ln
END Cast;
PROCEDURE Run*;
 VAR raw: Files.Reader; bytes: ARRAY 36 OF BYTE; f: Files.File; wr: Stores.Writer; rd: Stores.Reader;
     x,y: REAL; sr: SHORTREAL; i: INTEGER; j: LONGINT; s: SET;
     a,b,c,copy: Node; op: Change; st,st2: Stores.Store;
BEGIN
 Cast;
 f:=Files.dir.Temp(); ASSERT(f#NIL);
 x:=Math.Real(-1.5,MAX(INTEGER));
 wr.ConnectTo(f);
 wr.WriteReal(x); wr.WriteReal(Math.CopySign(0.0,-1.0));
 wr.WriteSReal(1.5); wr.WriteInt(-1234567);
 wr.WriteLong(123456789012345L); wr.WriteSet({0,7,31});
 ASSERT(wr.Pos()=36); wr.ConnectTo(NIL);
 raw:=f.NewReader(NIL); raw.SetPos(0); raw.ReadBytes(bytes,0,36);
 ASSERT(bytes[6]=-8); ASSERT(bytes[7]=-1); ASSERT(bytes[15]=-128);
 ASSERT(bytes[18]=-64); ASSERT(bytes[19]=63);
 ASSERT(bytes[20]=121); ASSERT(bytes[21]=41); ASSERT(bytes[22]=-19); ASSERT(bytes[23]=-1);
 ASSERT(bytes[32]=-127); ASSERT(bytes[33]=0); ASSERT(bytes[34]=0); ASSERT(bytes[35]=-128);
 raw:=NIL;
 rd.ConnectTo(f); rd.ReadReal(y); ASSERT(Bits(y)=Bits(x));
 rd.ReadReal(y); ASSERT(Math.SignBit(y)&(y=0.0));
 rd.ReadSReal(sr); ASSERT(sr=1.5);
 rd.ReadInt(i); ASSERT(i=-1234567);
 rd.ReadLong(j); ASSERT(j=123456789012345L);
 rd.ReadSet(s); ASSERT(s={0,7,31}); ASSERT(rd.Pos()=36);
 rd.ConnectTo(NIL);
 f:=Files.dir.Temp(); ASSERT(f#NIL);
 NEW(a); NEW(b); a.value:=1.25; b.value:=-2.5; a.next:=b; b.next:=a;
 Stores.InitDomain(a); Stores.Join(a,b); ASSERT(Stores.Joined(a,b));
 wr.ConnectTo(f); wr.WriteStore(a); wr.WriteStore(a); wr.ConnectTo(NIL);
 rd.ConnectTo(f); rd.ReadStore(st); ASSERT(~rd.readAlien); ASSERT(st IS Node);
 c:=st(Node); ASSERT(c# a); ASSERT(c.value=1.25); ASSERT(c.next.value=-2.5);
 ASSERT(c.next.next=c); ASSERT(Stores.Joined(c,c.next));
 rd.ReadStore(st2); ASSERT(st2=st); rd.ConnectTo(NIL);
 Kernel.Collect; ASSERT(c.next.next=c);
 copy:=Models.CopyOf(c)(Node); ASSERT(copy#c); ASSERT(copy.next#c.next);
 ASSERT(copy.next.next=copy); ASSERT(copy.value=c.value);
 NEW(op); op.node:=copy; Models.Do(copy,"Increment",op);
 ASSERT(copy.value=2.25); ASSERT(c.value=1.25);
 Kernel.Collect; ASSERT(copy.next.next=copy);
 DevCompilerLog.String("Original Stores primitives and cyclic Models graph passed"); DevCompilerLog.Ln
END Run;
END NativeStores.
