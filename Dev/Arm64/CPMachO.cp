MODULE DevCPMachO;
(** Direct ARM64 Mach-O executable writer, BSD-2-Clause.
    Standalone PIC modules and sealed processor-13 multi-module images.
    Linked images use writable dyld fixups and RX ARM64 startup code. *)
IMPORT S:=SYSTEM, Files, C:=DevCPCarm64, V:=DevCPVarm64, L:=DevCPLinkArm64, A64:=DevCPLarm64;
CONST
 page=4000H; entry=1000H; hashPage=1000H; base=100000000L; maxCode=100000H;
 headerSize=32; commandBytes=600; nCommands=11;
TYPE
 Buffer=POINTER TO ARRAY OF SHORTCHAR;
 Digest=ARRAY 8 OF INTEGER;
 Layout=RECORD old: LONGINT; off,size: INTEGER; exec: BOOLEAN END;
     Layouts=ARRAY 256 OF Layout;
VAR k: ARRAY 64 OF INTEGER;

PROCEDURE Add(a,b: INTEGER): INTEGER;
 VAR t: LONGINT;
BEGIN
 t:=LONG(a)+LONG(b);
 IF t>MAX(INTEGER) THEN DEC(t,100000000L)
 ELSIF t<MIN(INTEGER) THEN INC(t,100000000L) END;
 RETURN SHORT(t)
END Add;
PROCEDURE X(a,b: INTEGER): INTEGER;
BEGIN RETURN S.VAL(INTEGER,S.VAL(SET,a)/S.VAL(SET,b)) END X;
PROCEDURE A(a,b: INTEGER): INTEGER;
BEGIN RETURN S.VAL(INTEGER,S.VAL(SET,a)*S.VAL(SET,b)) END A;
PROCEDURE R(x,n: INTEGER): INTEGER;
BEGIN RETURN S.ROT(x,-n) END R;
PROCEDURE H(x,n: INTEGER): INTEGER;
BEGIN RETURN S.LSH(x,-n) END H;
PROCEDURE X3(a,b,c: INTEGER): INTEGER;
BEGIN RETURN X(X(a,b),c) END X3;

PROCEDURE HashPage(IN data: ARRAY OF SHORTCHAR; start,n: INTEGER; OUT h: Digest);
 VAR w: ARRAY 64 OF INTEGER; a,b,c,d,e,f,g,z,t,u,i,j,block,total,pos,v,bits: INTEGER;
BEGIN
 ASSERT((start>=0)&(n>=0)&(n<=hashPage)&(start<=LEN(data)-n));
 h[0]:=6A09E667H; h[1]:=0BB67AE85H; h[2]:=3C6EF372H; h[3]:=0A54FF53AH;
 h[4]:=510E527FH; h[5]:=9B05688CH; h[6]:=1F83D9ABH; h[7]:=5BE0CD19H;
 total:=(n+9+63) DIV 64*64; bits:=n*8;
 FOR block:=0 TO total DIV 64-1 DO
  FOR i:=0 TO 15 DO
   v:=0;
   FOR j:=0 TO 3 DO
    pos:=block*64+i*4+j;
    IF pos<n THEN t:=ORD(data[start+pos])
    ELSIF pos=n THEN t:=128
    ELSIF pos>=total-4 THEN t:=H(bits,(total-1-pos)*8) MOD 256
    ELSE t:=0 END;
    v:=X(S.LSH(v,8),t)
   END;
   w[i]:=v
  END;
  FOR i:=16 TO 63 DO
   t:=X3(R(w[i-15],7),R(w[i-15],18),H(w[i-15],3));
   u:=X3(R(w[i-2],17),R(w[i-2],19),H(w[i-2],10));
   w[i]:=Add(Add(w[i-16],t),Add(w[i-7],u))
  END;
  a:=h[0]; b:=h[1]; c:=h[2]; d:=h[3]; e:=h[4]; f:=h[5]; g:=h[6]; z:=h[7];
  FOR i:=0 TO 63 DO
   t:=Add(Add(z,X3(R(e,6),R(e,11),R(e,25))),A(e,f));
   t:=Add(Add(Add(t,A(X(e,-1),g)),k[i]),w[i]);
   u:=Add(X3(R(a,2),R(a,13),R(a,22)),X3(A(a,b),A(a,c),A(b,c)));
   z:=g; g:=f; f:=e; e:=Add(d,t); d:=c; c:=b; b:=a; a:=Add(t,u)
  END;
  h[0]:=Add(h[0],a); h[1]:=Add(h[1],b); h[2]:=Add(h[2],c); h[3]:=Add(h[3],d);
  h[4]:=Add(h[4],e); h[5]:=Add(h[5],f); h[6]:=Add(h[6],g); h[7]:=Add(h[7],z)
 END
END HashPage;

PROCEDURE Byte(VAR data: ARRAY OF SHORTCHAR; VAR pos: INTEGER; value: INTEGER);
BEGIN data[pos]:=SHORT(CHR(value MOD 256)); INC(pos) END Byte;
PROCEDURE LE(VAR data: ARRAY OF SHORTCHAR; VAR pos: INTEGER; value: LONGINT; count: INTEGER);
 VAR i: INTEGER;
BEGIN
 FOR i:=1 TO count DO Byte(data,pos,SHORT(value MOD 256)); value:=value DIV 256 END
END LE;
PROCEDURE W(VAR data: ARRAY OF SHORTCHAR; VAR pos: INTEGER; value: INTEGER);
BEGIN LE(data,pos,value,4) END W;
PROCEDURE Q(VAR data: ARRAY OF SHORTCHAR; VAR pos: INTEGER; value: LONGINT);
BEGIN LE(data,pos,value,8) END Q;
PROCEDURE BE(VAR data: ARRAY OF SHORTCHAR; VAR pos: INTEGER; value: INTEGER);
BEGIN
 Byte(data,pos,H(value,24)); Byte(data,pos,H(value,16)); Byte(data,pos,H(value,8)); Byte(data,pos,value)
END BE;
PROCEDURE Text(VAR data: ARRAY OF SHORTCHAR; VAR pos: INTEGER; IN name: ARRAY OF SHORTCHAR; size: INTEGER);
 VAR i: INTEGER;
BEGIN
 ASSERT(LEN(name$)<size);
 FOR i:=0 TO LEN(name$)-1 DO Byte(data,pos,ORD(name[i])) END;
 INC(pos,size-LEN(name$))
END Text;
PROCEDURE Cmd(VAR data: ARRAY OF SHORTCHAR; VAR pos: INTEGER; kind,size: INTEGER);
BEGIN W(data,pos,kind); W(data,pos,size) END Cmd;
PROCEDURE Segment(VAR data: ARRAY OF SHORTCHAR; VAR pos: INTEGER; IN name: ARRAY OF SHORTCHAR;
 address,vsize,off,fsize: LONGINT; prot,sections: INTEGER);
BEGIN
 Cmd(data,pos,19H,72+80*sections); Text(data,pos,name,16);
 Q(data,pos,address); Q(data,pos,vsize); Q(data,pos,off); Q(data,pos,fsize);
 W(data,pos,prot); W(data,pos,prot); W(data,pos,sections); W(data,pos,0)
END Segment;

PROCEDURE Write*(code: C.Code; fileName: Files.Name): BOOLEAN;
 VAR data: Buffer; h: Digest; f: Files.File; w: Files.Writer; loc: Files.Locator;
     size,textEnd,sigOff,slots,cdSize,sigSize,linkSize,pos,i,j,res: INTEGER;
BEGIN
 IF ~C.Resolved(code) OR (C.RelocCount(code)#0) OR (C.Count(code)<=0) OR (C.Count(code)>maxCode DIV 4) THEN RETURN FALSE END;
 size:=C.Count(code)*4;
 textEnd:=(entry+size+page-1) DIV page*page;
 sigOff:=textEnd+32; slots:=(sigOff+hashPage-1) DIV hashPage;
 cdSize:=104+slots*32; sigSize:=24+cdSize; linkSize:=32+sigSize;
 NEW(data,textEnd+linkSize); pos:=0;
 W(data,pos,0FEEDFACFH); W(data,pos,100000CH); W(data,pos,0); W(data,pos,2);
 W(data,pos,nCommands); W(data,pos,commandBytes); W(data,pos,200085H); W(data,pos,0);
 ASSERT(pos=headerSize);
 Segment(data^,pos,"__PAGEZERO",0,base,0,0,0,0);
 Segment(data^,pos,"__TEXT",base,textEnd,0,textEnd,5,1);
 Text(data^,pos,"__text",16); Text(data^,pos,"__TEXT",16);
 Q(data^,pos,base+entry); Q(data^,pos,size);
 W(data^,pos,entry); W(data^,pos,2); W(data^,pos,0); W(data^,pos,0);
 W(data^,pos,80000400H); W(data^,pos,0); W(data^,pos,0); W(data^,pos,0);
 Segment(data^,pos,"__LINKEDIT",base+textEnd,linkSize,textEnd,linkSize,1,0);
 (* Empty dyld fixup/export streams: the standalone code is PIC. *)
 Cmd(data^,pos,80000022H,48); INC(pos,40);
 Cmd(data^,pos,2,24); W(data^,pos,textEnd); W(data^,pos,1);
 W(data^,pos,textEnd+16); W(data^,pos,16);
 Cmd(data^,pos,0BH,80);
 W(data^,pos,0); W(data^,pos,0); W(data^,pos,0); W(data^,pos,1);
 W(data^,pos,1); W(data^,pos,0); INC(pos,48);
 Cmd(data^,pos,0EH,32); W(data^,pos,12); Text(data^,pos,"/usr/lib/dyld",20);
 Cmd(data^,pos,32H,24); W(data^,pos,1); W(data^,pos,0B0000H); W(data^,pos,0B0000H); W(data^,pos,0);
 Cmd(data^,pos,80000028H,24); Q(data^,pos,entry); Q(data^,pos,0);
 Cmd(data^,pos,0CH,56); W(data^,pos,24); W(data^,pos,0); W(data^,pos,10000H); W(data^,pos,10000H);
 Text(data^,pos,"/usr/lib/libSystem.B.dylib",32);
 Cmd(data^,pos,1DH,16); W(data^,pos,sigOff); W(data^,pos,sigSize);
 ASSERT(pos=headerSize+commandBytes);
 pos:=entry; FOR i:=0 TO C.Count(code)-1 DO W(data^,pos,C.WordAt(code,i)) END;
 (* nlist_64 _main, followed by the string table. *)
 pos:=textEnd; W(data^,pos,1); Byte(data^,pos,0FH); Byte(data^,pos,1);
 LE(data^,pos,0,2); Q(data^,pos,base+entry); INC(pos); Text(data^,pos,"_main",15);
 ASSERT(pos=sigOff);
 (* Embedded signature superblob and SHA-256 CodeDirectory v0x20400.
    4 KiB signature pages are independent of the 16 KiB VM alignment. *)
 BE(data^,pos,0FADE0CC0H); BE(data^,pos,sigSize); BE(data^,pos,1);
 BE(data^,pos,0); BE(data^,pos,24); INC(pos,4);
 BE(data^,pos,0FADE0C02H); BE(data^,pos,cdSize); BE(data^,pos,20400H);
 BE(data^,pos,20002H); BE(data^,pos,104); BE(data^,pos,88);
 BE(data^,pos,0); BE(data^,pos,slots); BE(data^,pos,sigOff);
 Byte(data^,pos,32); Byte(data^,pos,2); Byte(data^,pos,0); Byte(data^,pos,12);
 INC(pos,24); (* spare2, scatter, team, spare3, codeLimit64 *)
 BE(data^,pos,0); BE(data^,pos,0); (* execSegBase *)
 BE(data^,pos,0); BE(data^,pos,textEnd); (* execSegLimit *)
 BE(data^,pos,0); BE(data^,pos,1); (* execSegFlags *)
 ASSERT(pos=sigOff+24+88); Text(data^,pos,"org.bbcp.arm64",16);
 FOR i:=0 TO slots-1 DO
  HashPage(data^,i*hashPage,MIN(hashPage,sigOff-i*hashPage),h);
  FOR j:=0 TO 7 DO BE(data^,pos,h[j]) END
 END;
 ASSERT(pos=LEN(data));
 loc:=Files.dir.This(""); f:=Files.dir.New(loc,Files.dontAsk);
 IF f=NIL THEN RETURN FALSE END;
 w:=f.NewWriter(NIL);
 FOR i:=0 TO LEN(data)-1 DO w.WriteByte(S.VAL(BYTE,data[i])) END;
 f.Register(fileName,"",Files.dontAsk,res); f.Close;
 RETURN res=0
END Write;

(* Compact the sealed image into RX text and RW data. Original section
   offsets are translated only here; the OCF representation is unchanged. *)


PROCEDURE Translate(IN map: Layouts; count: INTEGER; old: LONGINT): INTEGER;
 VAR i: INTEGER;
BEGIN
 i:=SHORT(old DIV 100000H);
 ASSERT((i>=0)&(i<count)&(old>=map[i].old)&(old-map[i].old<=map[i].size));
 RETURN map[i].off+SHORT(old-map[i].old)
END Translate;

PROCEDURE PutW(VAR d: ARRAY OF SHORTCHAR; p,v: INTEGER);
BEGIN W(d,p,v) END PutW;
PROCEDURE PutQ(VAR d: ARRAY OF SHORTCHAR; p: INTEGER; v: LONGINT);
BEGIN Q(d,p,v) END PutQ;
PROCEDURE GetW(IN d: ARRAY OF SHORTCHAR; p: INTEGER): INTEGER;
 VAR v: INTEGER;
BEGIN S.GET(S.ADR(d[p]),v); RETURN v END GetW;
PROCEDURE GetQ(IN d: ARRAY OF SHORTCHAR; p: INTEGER): LONGINT;
 VAR v: LONGINT;
BEGIN S.GET(S.ADR(d[p]),v); RETURN v END GetQ;
PROCEDURE Uleb(VAR d: ARRAY OF SHORTCHAR; VAR p: INTEGER; n: INTEGER);
BEGIN
 ASSERT(n>=0);
 WHILE n>=128 DO Byte(d,p,128+n MOD 128); n:=n DIV 128 END;
 Byte(d,p,n)
END Uleb;
PROCEDURE Rebase(VAR d: ARRAY OF SHORTCHAR; VAR p: INTEGER; off: INTEGER);
BEGIN Byte(d,p,22H); Uleb(d,p,off); Byte(d,p,51H) END Rebase;
PROCEDURE Bind(VAR d: ARRAY OF SHORTCHAR; VAR p: INTEGER; off: INTEGER; IN name: L.Name);
 VAR i: INTEGER;
BEGIN
 Byte(d,p,12H); Byte(d,p,40H); Byte(d,p,ORD("_"));
 FOR i:=0 TO LEN(name$)-1 DO Byte(d,p,ORD(name[i])) END;
 Byte(d,p,0); Byte(d,p,51H); Byte(d,p,72H); Uleb(d,p,off); Byte(d,p,90H)
END Bind;

PROCEDURE FinishImage(body,reb,bind: Buffer; r,b,textEnd,dataEnd,rebOff,bindOff,symOff,strOff,sigOff,slots,cdSize,sigSize,total: INTEGER; fileName: Files.Name): BOOLEAN;
 VAR data: Buffer; p,i,j,res,linkSize: INTEGER; h: Digest; f: Files.File; w: Files.Writer; loc: Files.Locator;
BEGIN
 NEW(data,total);
 FOR i:=0 TO LEN(body)-1 DO data[i]:=body[i] END;
 FOR i:=0 TO r-1 DO data[rebOff+i]:=reb[i] END;
 FOR i:=0 TO b-1 DO data[bindOff+i]:=bind[i] END;
 linkSize:=total-dataEnd; p:=0;
 W(data^,p,0FEEDFACFH); W(data^,p,100000CH); W(data^,p,0); W(data^,p,2);
 W(data^,p,13); W(data^,p,832); W(data^,p,200085H); W(data^,p,0);
 Segment(data^,p,"__PAGEZERO",0,base,0,0,0,0);
 Segment(data^,p,"__TEXT",base,textEnd,0,textEnd,5,1);
 Text(data^,p,"__text",16); Text(data^,p,"__TEXT",16);
 Q(data^,p,base+entry); Q(data^,p,textEnd-entry);
 W(data^,p,entry); W(data^,p,2); W(data^,p,0); W(data^,p,0);
 W(data^,p,80000400H); W(data^,p,0); W(data^,p,0); W(data^,p,0);
 Segment(data^,p,"__DATA",base+textEnd,dataEnd-textEnd,textEnd,dataEnd-textEnd,3,1);
 Text(data^,p,"__data",16); Text(data^,p,"__DATA",16);
 Q(data^,p,base+textEnd); Q(data^,p,dataEnd-textEnd);
 W(data^,p,textEnd); W(data^,p,3); INC(p,24);
 Segment(data^,p,"__LINKEDIT",base+dataEnd,(linkSize+page-1) DIV page*page,dataEnd,linkSize,1,0);
 Cmd(data^,p,80000022H,48); W(data^,p,rebOff); W(data^,p,r); W(data^,p,bindOff); W(data^,p,b); INC(p,24);
 Cmd(data^,p,2,24); W(data^,p,symOff); W(data^,p,1); W(data^,p,strOff); W(data^,p,16);
 Cmd(data^,p,0BH,80); W(data^,p,0); W(data^,p,0); W(data^,p,0); W(data^,p,1);
 W(data^,p,1); W(data^,p,0); INC(p,48);
 Cmd(data^,p,0EH,32); W(data^,p,12); Text(data^,p,"/usr/lib/dyld",20);
 Cmd(data^,p,32H,24); W(data^,p,1); W(data^,p,0B0000H); W(data^,p,0B0000H); W(data^,p,0);
 Cmd(data^,p,80000028H,24); Q(data^,p,entry); Q(data^,p,0);
 Cmd(data^,p,0CH,56); W(data^,p,24); W(data^,p,0); W(data^,p,10000H); W(data^,p,10000H);
 Text(data^,p,"/usr/lib/libSystem.B.dylib",32);
 Cmd(data^,p,0CH,80); W(data^,p,24); W(data^,p,0); W(data^,p,10000H); W(data^,p,10000H);
 Text(data^,p,"@loader_path/libbbcp-kernel.dylib",56);
 Cmd(data^,p,1DH,16); W(data^,p,sigOff); W(data^,p,sigSize);
 ASSERT(p=32+832);
 p:=symOff; W(data^,p,1); Byte(data^,p,0FH); Byte(data^,p,1); LE(data^,p,0,2); Q(data^,p,base+entry);
 INC(p); Text(data^,p,"_main",15); ASSERT(p=sigOff);
 BE(data^,p,0FADE0CC0H); BE(data^,p,sigSize); BE(data^,p,1);
 BE(data^,p,0); BE(data^,p,24); INC(p,4);
 BE(data^,p,0FADE0C02H); BE(data^,p,cdSize); BE(data^,p,20400H);
 BE(data^,p,20002H); BE(data^,p,104); BE(data^,p,88);
 BE(data^,p,0); BE(data^,p,slots); BE(data^,p,sigOff);
 Byte(data^,p,32); Byte(data^,p,2); Byte(data^,p,0); Byte(data^,p,12);
 INC(p,24); (* spare2, scatter, team, spare3, codeLimit64 *)
 BE(data^,p,0); BE(data^,p,0); (* execSegBase *)
 BE(data^,p,0); BE(data^,p,textEnd); (* execSegLimit *)
 BE(data^,p,0); BE(data^,p,1); (* execSegFlags *)
 ASSERT(p=sigOff+24+88); Text(data^,p,"org.bbcp.arm64",16);
 FOR i:=0 TO slots-1 DO
  HashPage(data^,i*hashPage,MIN(hashPage,sigOff-i*hashPage),h);
  FOR j:=0 TO 7 DO BE(data^,p,h[j]) END
 END;
 ASSERT(p=LEN(data));
 loc:=Files.dir.This(""); f:=Files.dir.New(loc,Files.dontAsk);
 IF f=NIL THEN RETURN FALSE END;
 w:=f.NewWriter(NIL);
 FOR i:=0 TO LEN(data)-1 DO w.WriteByte(S.VAL(BYTE,data[i])) END;
 f.Register(fileName,"",Files.dontAsk,res); f.Close;
 RETURN res=0
END FinishImage;

PROCEDURE WriteLinked(im: L.Image; fileName: Files.Name; IN commandModule: L.Name): BOOLEAN;
 VAR map: Layouts; data,reb,bind: Buffer; tmp: POINTER TO ARRAY OF BYTE;
     name: L.Name; h: Digest; f: Files.File; w: Files.Writer; loc: Files.Locator;
     n,i,j,k,p,q,r,b,idx,rd,site,slot,textEnd,dataEnd,got,boot,head,desc,target,
     imports,refs,linkOff,rebOff,bindOff,symOff,strOff,sigOff,slots,cdSize,sigSize,
     total,res,commands: INTEGER; old,value: LONGINT; executable: BOOLEAN;
BEGIN
 L.Seal(im); n:=L.SegmentCount(im); ASSERT((n>0)&(n<=LEN(map)));
 p:=entry+1024; (* entry stub, at most 64 calls *)
 FOR i:=0 TO n-1 DO
  L.SegmentInfo(im,i,map[i].old,map[i].size,map[i].exec);
  IF map[i].exec THEN map[i].off:=p; p:=(p+map[i].size+15) DIV 16*16 END
 END;
 textEnd:=(p+page-1) DIV page*page; p:=textEnd;
 FOR i:=0 TO n-1 DO
  IF ~map[i].exec THEN map[i].off:=p; p:=(p+map[i].size+15) DIV 16*16 END
 END;
 boot:=p; got:=boot+32; slot:=got; k:=0; j:=0;
 WHILE L.NextFixup(im,k,old,name) DO
  IF map[SHORT(old DIV 100000H)].exec THEN INC(slot,8) END;
  INC(j)
 END;
 dataEnd:=(slot+page-1) DIV page*page;
 NEW(data,dataEnd); NEW(reb,(j+n*2+8)*12); NEW(bind,(j+1)*280);
 FOR i:=0 TO n-1 DO
  NEW(tmp,MAX(1,map[i].size)); L.ReadSegment(im,i,0,map[i].size,tmp^);
  FOR j:=0 TO map[i].size-1 DO data[map[i].off+j]:=SHORT(CHR(tmp[j] MOD 256)) END
 END;
 r:=0; b:=0; Byte(reb^,r,11H); k:=0; slot:=got;
 WHILE L.NextFixup(im,k,old,name) DO
  idx:=SHORT(old DIV 100000H); site:=Translate(map,n,old); value:=GetQ(data^,site);
  IF map[idx].exec THEN
   (* Only the canonical LDR literal; B; .quad sequence is accepted. *)
   IF site-map[idx].off<8 THEN RETURN FALSE END;
   rd:=GetW(data^,site-8) MOD 32;
   IF (rd=31) OR (GetW(data^,site-8)#A64.Literal(FALSE,8,rd,8)) OR
      (GetW(data^,site-4)#A64.Branch(FALSE,12)) THEN RETURN FALSE END;
   PutW(data^,site-8,A64.PageAddress(rd,slot DIV 4096-(site-8) DIV 4096));
   PutW(data^,site-4,A64.LoadStore(TRUE,FALSE,8,rd,rd,slot MOD 4096));
   PutW(data^,site,A64.Nop()); PutW(data^,site+4,A64.Nop()); site:=slot; INC(slot,8)
  END;
  IF name="" THEN
   PutQ(data^,site,base+Translate(map,n,value)); Rebase(reb^,r,site-textEnd)
  ELSE
   PutQ(data^,site,0); Bind(bind^,b,site-textEnd,name)
  END
 END;
 (* Prelink original Kernel.Module list and import reference counts.
    BootInfo is a static untagged record; command startup fills argc/argv. *)
 head:=0;
 FOR i:=0 TO n DIV 4-1 DO
  desc:=map[4*i+1].off;
  IF head#0 THEN PutQ(data^,desc,base+head); Rebase(reb^,r,desc-textEnd) END;
  head:=desc;
  PutW(data^,desc+8,ORD(S.VAL(SET,GetW(data^,desc+8))+{16}));
  refs:=GetW(data^,desc+56);
  IF refs>0 THEN
   imports:=SHORT(GetQ(data^,desc+136)-base);
   FOR j:=0 TO refs-1 DO
    value:=GetQ(data^,imports+j*8);
    IF value#0 THEN target:=SHORT(value-base); PutW(data^,target+12,GetW(data^,target+12)+1) END
   END
  END
 END;
 PutQ(data^,boot,base+head); Rebase(reb^,r,boot-textEnd);
 site:=Translate(map,n,L.ExportOffset(im,"Kernel","bootInfo"));
 PutQ(data^,site,base+boot); Rebase(reb^,r,site-textEnd);
 Byte(reb^,r,0); Byte(bind^,b,0);
 (* LC_MAIN preserves its caller's frame and invokes module bodies in
    dependency order, just like the original bootstrap launcher. *)
 p:=entry;
 IF commandModule="" THEN W(data^,p,0A9BF7BFDH)
 ELSE
  W(data^,p,0A9BE7BFDH); (* stp fp,lr,[sp,#-32]! *)
  W(data^,p,0A90153F3H); (* stp x19,x20,[sp,#16] *)
  W(data^,p,0AA0003F3H); W(data^,p,0AA0103F4H); (* mov x19,x0; mov x20,x1 *)
  (* BootInfo uses untagged C string pointers, with argv@8 and argc@16.
     Populate the native vector before the first module initializer. *)
  W(data^,p,A64.PageAddress(9,boot DIV 4096-p DIV 4096));
  W(data^,p,A64.LoadStore(FALSE,FALSE,8,20,9,boot MOD 4096+8));
  W(data^,p,A64.LoadStore(FALSE,FALSE,4,19,9,boot MOD 4096+16))
 END;
 W(data^,p,910003FDH);
 FOR i:=0 TO n DIV 4-1 DO
  target:=map[4*i+2].off; W(data^,p,A64.Branch(TRUE,target-p))
 END;
 IF commandModule="" THEN
  W(data^,p,52800000H); W(data^,p,0A8C17BFDH)
 ELSE
  (* Restore the original LC_MAIN argc/argv and call the typed CP dispatcher. *)
  W(data^,p,0AA1303E0H); W(data^,p,0AA1403E1H);
  target:=Translate(map,n,L.ExportOffset(im,commandModule,"Run"));
  W(data^,p,A64.Branch(TRUE,target-p));
  W(data^,p,0A94153F3H); W(data^,p,0A8C27BFDH)
 END;
 W(data^,p,0D65F03C0H); ASSERT(p<=entry+1024);
 (* Linkedit and signature are constructed after all pointer slots. *)
 linkOff:=dataEnd; rebOff:=linkOff; bindOff:=rebOff+r;
 symOff:=(bindOff+b+7) DIV 8*8; strOff:=symOff+16;
 sigOff:=strOff+16; slots:=(sigOff+hashPage-1) DIV hashPage;
 cdSize:=104+slots*32; sigSize:=24+cdSize; total:=sigOff+sigSize;
 (* The initial data buffer contains the mapped sections. Extend it
    into the final file without changing any VM/file offsets. *)
 RETURN FinishImage(data,reb,bind,r,b,textEnd,dataEnd,rebOff,bindOff,symOff,strOff,sigOff,slots,cdSize,sigSize,total,fileName)
END WriteLinked;

PROCEDURE WriteImage*(im: L.Image; fileName: Files.Name): BOOLEAN;
BEGIN RETURN WriteLinked(im,fileName,"") END WriteImage;

(* commandModule exports Run*(argc: INTEGER; argv: LONGINT): INTEGER.
   argv is the native C vector, not Kernel.BootInfo's CP string vector. *)
PROCEDURE WriteCommandImage*(im: L.Image; fileName: Files.Name; IN commandModule: L.Name): BOOLEAN;
BEGIN
 ASSERT(commandModule#""); RETURN WriteLinked(im,fileName,commandModule)
END WriteCommandImage;

PROCEDURE Compile*(sourceName,outputName: Files.Name): BOOLEAN;
 VAR code: C.Code; loc: Files.Locator;
BEGIN
 loc:=Files.dir.This("");
 IF (sourceName=outputName) OR Files.dir.SameFile(loc,sourceName,loc,outputName) THEN RETURN FALSE END;
 V.CompileStandalone(sourceName,code);
 RETURN (code#NIL) & Write(code,outputName)
END Compile;
BEGIN
 k[0]:=0428A2F98H; k[1]:=071374491H; k[2]:=0B5C0FBCFH; k[3]:=0E9B5DBA5H;
 k[4]:=03956C25BH; k[5]:=059F111F1H; k[6]:=0923F82A4H; k[7]:=0AB1C5ED5H;
 k[8]:=0D807AA98H; k[9]:=012835B01H; k[10]:=0243185BEH; k[11]:=0550C7DC3H;
 k[12]:=072BE5D74H; k[13]:=080DEB1FEH; k[14]:=09BDC06A7H; k[15]:=0C19BF174H;
 k[16]:=0E49B69C1H; k[17]:=0EFBE4786H; k[18]:=00FC19DC6H; k[19]:=0240CA1CCH;
 k[20]:=02DE92C6FH; k[21]:=04A7484AAH; k[22]:=05CB0A9DCH; k[23]:=076F988DAH;
 k[24]:=0983E5152H; k[25]:=0A831C66DH; k[26]:=0B00327C8H; k[27]:=0BF597FC7H;
 k[28]:=0C6E00BF3H; k[29]:=0D5A79147H; k[30]:=006CA6351H; k[31]:=014292967H;
 k[32]:=027B70A85H; k[33]:=02E1B2138H; k[34]:=04D2C6DFCH; k[35]:=053380D13H;
 k[36]:=0650A7354H; k[37]:=0766A0ABBH; k[38]:=081C2C92EH; k[39]:=092722C85H;
 k[40]:=0A2BFE8A1H; k[41]:=0A81A664BH; k[42]:=0C24B8B70H; k[43]:=0C76C51A3H;
 k[44]:=0D192E819H; k[45]:=0D6990624H; k[46]:=0F40E3585H; k[47]:=0106AA070H;
 k[48]:=019A4C116H; k[49]:=01E376C08H; k[50]:=02748774CH; k[51]:=034B0BCB5H;
 k[52]:=0391C0CB3H; k[53]:=04ED8AA4AH; k[54]:=05B9CCA4FH; k[55]:=0682E6FF3H;
 k[56]:=0748F82EEH; k[57]:=078A5636FH; k[58]:=084C87814H; k[59]:=08CC70208H;
 k[60]:=090BEFFFAH; k[61]:=0A4506CEBH; k[62]:=0BEF9A3F7H; k[63]:=0C67178F2H
END DevCPMachO.
