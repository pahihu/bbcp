MODULE DevCPLinkArm64;
(** Processor-13 OCF static linker. BSD-2-Clause.
    Link against synthetic LP64 addresses, then normalize internal
    pointers to image offsets. No host addresses are embedded. *)
IMPORT S:=SYSTEM, Files;
CONST
 origin=100000000L; stride=100000H; moduleStride=400000H;
 maxModules=64; maxExports=10000; maxImports=256; maxFile=400000H;
 patched=0; pointer=1; external=2; occupied=3;
TYPE
 Name*=ARRAY 256 OF SHORTCHAR;
 Buffer=POINTER TO ARRAY OF BYTE;
 Segment=POINTER TO RECORD
  size: INTEGER; bytes, marks: Buffer
 END;
 Fix=POINTER TO RECORD
  site: LONGINT; kind,offset: INTEGER; next: Fix
 END;
 Export=RECORD
  name: Name; fp,off,kind: INTEGER; ref: LONGINT
 END;
 Mod=POINTER TO RECORD
  name: Name; base: LONGINT; seg: ARRAY 4 OF Segment;
  imports: POINTER TO ARRAY OF Name; nImports: INTEGER;
  exports: POINTER TO ARRAY OF Export; nExports: INTEGER
 END;
 Foreign=POINTER TO RECORD site: LONGINT; name: Name; next: Foreign END;
 Image*=POINTER TO RECORD
  mods: ARRAY maxModules OF Mod; count: INTEGER;
  first,last: Foreign; sealed: BOOLEAN
 END;
 Input=RECORD data: Buffer; pos: INTEGER END;
 Output=RECORD writer: Files.Writer; bytes: ARRAY 4096 OF BYTE; pos: INTEGER END;

PROCEDURE U(b: BYTE): INTEGER;
BEGIN RETURN b MOD 256 END U;
PROCEDURE B(n: INTEGER): BYTE;
BEGIN RETURN S.VAL(BYTE,SHORT(CHR(n MOD 256))) END B;

PROCEDURE Byte(VAR in: Input): INTEGER;
BEGIN ASSERT(in.pos<LEN(in.data)); INC(in.pos); RETURN U(in.data[in.pos-1]) END Byte;
PROCEDURE Word(VAR in: Input): INTEGER;
 VAR x: LONGINT; i,b: INTEGER;
BEGIN
 x:=0; FOR i:=0 TO 3 DO b:=Byte(in); x:=x+LONG(b)*ASH(1L,8*i) END;
 IF x>MAX(INTEGER) THEN DEC(x,100000000L) END;
 RETURN SHORT(x)
END Word;
PROCEDURE Num(VAR in: Input): INTEGER;
 VAR b,shift: INTEGER; n: LONGINT;
BEGIN
 n:=0; shift:=0;
 REPEAT
  ASSERT(shift<35); b:=Byte(in);
  INC(n,LONG(b MOD 128)*ASH(1L,shift)); INC(shift,7)
 UNTIL b<128;
 IF b>=64 THEN DEC(n,ASH(1L,shift)) END;
 ASSERT((n>=MIN(INTEGER))&(n<=MAX(INTEGER)));
 RETURN SHORT(n)
END Num;
PROCEDURE FileName(VAR in: Input; OUT name: Name);
 VAR i,b: INTEGER;
BEGIN
 i:=0; b:=Byte(in);
 WHILE b#0 DO
  ASSERT(i<LEN(name)-1); name[i]:=SHORT(CHR(b)); INC(i); b:=Byte(in)
 END;
 name[i]:=0X
END FileName;

PROCEDURE Locate(im: Image; adr: LONGINT; bytes: INTEGER; OUT seg: Segment; OUT off: INTEGER);
 VAR n,m,s: INTEGER; d: LONGINT;
BEGIN
 ASSERT((adr>=origin)&(adr<origin+LONG(im.count)*moduleStride));
 d:=adr-origin; n:=SHORT(d DIV stride); m:=n DIV 4; s:=n MOD 4;
 seg:=im.mods[m].seg[s]; ASSERT(seg#NIL);
 off:=SHORT(d MOD stride);
 ASSERT((bytes>=0)&(off<=seg.size)&(bytes<=seg.size-off))
END Locate;
PROCEDURE Read8(im: Image; adr: LONGINT): INTEGER;
 VAR s: Segment; off: INTEGER;
BEGIN Locate(im,adr,1,s,off); RETURN U(s.bytes[off]) END Read8;
PROCEDURE Read32(im: Image; adr: LONGINT): INTEGER;
 VAR s: Segment; off,x: INTEGER;
BEGIN
 Locate(im,adr,4,s,off); S.GET(S.ADR(s.bytes[off]),x); RETURN x
END Read32;
PROCEDURE Read64(im: Image; adr: LONGINT): LONGINT;
 VAR s: Segment; off: INTEGER; x: LONGINT;
BEGIN
 Locate(im,adr,8,s,off); S.GET(S.ADR(s.bytes[off]),x); RETURN x
END Read64;
PROCEDURE Write64(im: Image; adr,x: LONGINT);
 VAR s: Segment; off: INTEGER; flags: SET;
BEGIN
 Locate(im,adr,8,s,off); S.PUT(S.ADR(s.bytes[off]),x);
 flags:=S.VAL(SET,U(s.marks[off])); INCL(flags,pointer);
 s.marks[off]:=B(ORD(flags))
END Write64;
PROCEDURE Mark(im: Image; adr: LONGINT; flag: INTEGER);
 VAR s: Segment; off,i: INTEGER; flags: SET;
BEGIN
 Locate(im,adr,8,s,off);
 IF flag=patched THEN
  FOR i:=off TO off+7 DO
   flags:=S.VAL(SET,U(s.marks[i])); ASSERT(~(occupied IN flags));
   INCL(flags,occupied); s.marks[i]:=B(ORD(flags))
  END
 END;
 flags:=S.VAL(SET,U(s.marks[off])); ASSERT(~(flag IN flags));
 INCL(flags,flag); s.marks[off]:=B(ORD(flags))
END Mark;
PROCEDURE CString(im: Image; adr: LONGINT; OUT name: Name);
 VAR i,b: INTEGER;
BEGIN
 i:=0; b:=Read8(im,adr);
 WHILE b#0 DO
  ASSERT(i<LEN(name)-1); name[i]:=SHORT(CHR(b)); INC(i); b:=Read8(im,adr+i)
 END;
 name[i]:=0X
END CString;
PROCEDURE Base(m: Mod; section: INTEGER): LONGINT;
BEGIN RETURN m.base+LONG(section)*stride END Base;
PROCEDURE Find(im: Image; IN name: Name): Mod;
 VAR i: INTEGER;
BEGIN
 i:=0; WHILE (i<im.count)&(im.mods[i].name#name) DO INC(i) END;
 IF i<im.count THEN RETURN im.mods[i] ELSE RETURN NIL END
END Find;
PROCEDURE GetExport(m: Mod; IN name: Name; key: INTEGER; OUT e: Export);
 VAR i: INTEGER;
BEGIN
 i:=0;
 WHILE (i<m.nExports)&~(((name#"")&(m.exports[i].name=name)) OR
   ((name="")&(m.exports[i].name="")&(m.exports[i].off=key))) DO INC(i) END;
 ASSERT(i<m.nExports); e:=m.exports[i]
END GetExport;

PROCEDURE ReadChain(im: Image; m: Mod; VAR in: Input): Fix;
 VAR head,tail,f: Fix; link,offset,word: INTEGER; site: LONGINT;
BEGIN
 head:=NIL; tail:=NIL; link:=Num(in);
 WHILE link#0 DO
  offset:=Num(in);
  WHILE link#0 DO
   ASSERT(link#MIN(INTEGER));
   IF link>0 THEN
    ASSERT((link MOD 8=0)&(link<=m.seg[2].size-8)); site:=Base(m,2)+link
   ELSIF -link<m.seg[0].size THEN
    ASSERT(-link<=m.seg[0].size-8); site:=Base(m,0)-link
   ELSE
    ASSERT(-link-m.seg[0].size<=m.seg[1].size-8); site:=Base(m,1)-link-m.seg[0].size
   END;
   Mark(im,site,patched); word:=Read32(im,site);
   ASSERT(Read32(im,site+4)=11223344H);
   NEW(f); f.site:=site; f.offset:=offset; f.kind:=word DIV 1000000H;
   ASSERT((f.kind=100) OR (f.kind=102));
   IF tail=NIL THEN head:=f ELSE tail.next:=f END; tail:=f;
   link:=word MOD 1000000H; IF link>=800000H THEN DEC(link,1000000H) END
  END;
  link:=Num(in)
 END;
 RETURN head
END ReadChain;
PROCEDURE FixChain(im: Image; f: Fix; adr: LONGINT);
 VAR x: LONGINT;
BEGIN
 WHILE f#NIL DO
  IF f.kind=100 THEN x:=adr+f.offset ELSE ASSERT(f.kind=102); x:=Read64(im,adr+f.offset) END;
  Write64(im,f.site,x); f:=f.next
 END
END FixChain;
PROCEDURE ForeignChain(im: Image; f: Fix; IN name: Name);
 VAR item: Foreign;
BEGIN
 WHILE f#NIL DO
  ASSERT((f.kind=100)&(f.offset=0));
  NEW(item); item.site:=f.site; item.name:=name;
  IF im.last=NIL THEN im.first:=item ELSE im.last.next:=item END;
  im.last:=item; Write64(im,f.site,0); Mark(im,f.site,external); f:=f.next
 END
END ForeignChain;

PROCEDURE New*(): Image;
 VAR im: Image;
BEGIN NEW(im); RETURN im END New;

PROCEDURE Add*(im: Image; path: Files.Name);
 VAR in: Input; f: Files.File; r: Files.Reader; loc: Files.Locator;
     m,k,target: Mod; a,b,chain: Fix; seg: Segment; e: Export; name,key: Name;
     n,hs,sz,i,j,kind,fp,opts: INTEGER; names,exports,p,adr: LONGINT;
BEGIN
 ASSERT((im#NIL)&~im.sealed&(im.count<maxModules));
 loc:=Files.dir.This(""); f:=Files.dir.Old(loc,path,TRUE); ASSERT(f#NIL);
 n:=f.Length(); ASSERT((n>=28)&(n<=maxFile));
 NEW(in.data,n); r:=f.NewReader(NIL); r.ReadBytes(in.data^,0,n); ASSERT(r.Pos()=n);
 f.Close; in.pos:=0;
 ASSERT(Word(in)=6F4F4346H); ASSERT(Word(in)=13);
 hs:=Word(in); ASSERT((hs>=28)&(hs<=n));
 NEW(m); m.base:=origin+LONG(im.count)*moduleStride;
 FOR i:=0 TO 3 DO
  sz:=Word(in); ASSERT((sz>=0)&(sz<stride));
  NEW(seg); seg.size:=sz; NEW(seg.bytes,MAX(1,sz)); NEW(seg.marks,MAX(1,sz)); m.seg[i]:=seg
 END;
 m.nImports:=Num(in); ASSERT((m.nImports>=0)&(m.nImports<maxImports));
 FileName(in,m.name); ASSERT(Find(im,m.name)=NIL);
 IF m.nImports>0 THEN NEW(m.imports,m.nImports) END;
 FOR i:=0 TO m.nImports-1 DO FileName(in,m.imports[i]) END;
 ASSERT(in.pos<=hs); in.pos:=hs;
 FOR i:=0 TO 2 DO
  seg:=m.seg[i]; ASSERT(seg.size<=n-in.pos);
  FOR j:=0 TO seg.size-1 DO seg.bytes[j]:=in.data[in.pos+j] END;
  INC(in.pos,seg.size)
 END;
 im.mods[im.count]:=m; INC(im.count);
 a:=ReadChain(im,m,in); b:=ReadChain(im,m,in);
 FOR i:=0 TO 3 DO chain:=ReadChain(im,m,in); FixChain(im,chain,Base(m,i)) END;
 adr:=Base(m,1);
 ASSERT(Read64(im,adr+80)=Base(m,2)); ASSERT(Read64(im,adr+88)=Base(m,3));
 ASSERT(Read32(im,adr+56)=m.nImports); CString(im,adr+152,name); ASSERT(name=m.name);
 names:=Read64(im,adr+120); exports:=Read64(im,adr+144);
 m.nExports:=Read32(im,exports); ASSERT((m.nExports>=0)&(m.nExports<maxExports));
 IF m.nExports>0 THEN NEW(m.exports,m.nExports) END;
 FOR i:=0 TO m.nExports-1 DO
  p:=exports+4+24*i; e.fp:=Read32(im,p); e.off:=Read32(im,p+4);
  kind:=Read32(im,p+8); e.kind:=kind MOD 16; e.ref:=Read64(im,p+16);
  CString(im,names+kind DIV 256,e.name); m.exports[i]:=e
 END;
 key:="Kernel"; k:=Find(im,key); ASSERT(k#NIL);
 key:="NewRec"; GetExport(k,key,0,e); FixChain(im,a,Base(k,2)+e.off);
 key:="NewArr"; GetExport(k,key,0,e); FixChain(im,b,Base(k,2)+e.off);
 FOR i:=0 TO m.nImports-1 DO
  kind:=Num(in); key:=m.imports[i];
  IF key[0]#"$" THEN target:=Find(im,key); ASSERT((target#NIL)&(target#m))
  ELSE ASSERT(key="$bbcp-kernel") END;
  WHILE kind#0 DO
   FileName(in,name); fp:=Num(in);
   IF key[0]="$" THEN
    ASSERT(kind=4); chain:=ReadChain(im,m,in); ForeignChain(im,chain,name)
   ELSE
    GetExport(target,name,fp,e); ASSERT(e.kind=kind);
    IF kind=2 THEN
     opts:=Num(in); IF ODD(opts) THEN ASSERT(e.off=fp) ELSE ASSERT(e.fp=fp) END;
     chain:=ReadChain(im,m,in); FixChain(im,chain,e.ref)
    ELSIF (kind=3) OR (kind=4) THEN
     ASSERT(e.fp=fp); chain:=ReadChain(im,m,in);
     IF kind=3 THEN p:=Base(target,3) ELSE p:=Base(target,2) END;
     FixChain(im,chain,p+e.off)
    ELSE ASSERT((kind=1)&(e.fp=fp)) END
   END;
   kind:=Num(in)
  END;
  IF key[0]#"$" THEN Write64(im,Read64(im,adr+136)+8*i,target.base+stride) END
 END;
 ASSERT(in.pos=n)
END Add;

PROCEDURE Seal*(im: Image);
 VAR i,j,k,off: INTEGER; seg,dest: Segment; x,site: LONGINT; flags: SET;
BEGIN
 ASSERT((im#NIL)&(im.count>0));
 IF im.sealed THEN RETURN END;
 FOR i:=0 TO im.count-1 DO
  FOR j:=0 TO 3 DO
   seg:=im.mods[i].seg[j];
   FOR k:=0 TO seg.size-1 DO
    flags:=S.VAL(SET,U(seg.marks[k]));
    IF (pointer IN flags)&~(external IN flags) THEN
     site:=Base(im.mods[i],j)+k; x:=Read64(im,site);
     IF x#0 THEN
      Locate(im,x,0,dest,off); Write64(im,site,x-origin)
     ELSE
      EXCL(flags,pointer); seg.marks[k]:=B(ORD(flags))
     END
    END
   END
  END
 END;
 im.sealed:=TRUE
END Seal;

(* Target-format consumers use this sealed, address-free view instead
   of parsing C header text. Segment offsets and fixup sites are relative
   to the complete image; a nonempty binding name means foreign. *)
PROCEDURE SegmentCount*(im: Image): INTEGER;
BEGIN ASSERT(im.sealed); RETURN im.count*4 END SegmentCount;
PROCEDURE SegmentInfo*(im: Image; index: INTEGER; OUT offset: LONGINT; OUT size: INTEGER; OUT executable: BOOLEAN);
BEGIN
 ASSERT(im.sealed&(index>=0)&(index<im.count*4));
 offset:=LONG(index)*stride; size:=im.mods[index DIV 4].seg[index MOD 4].size;
 executable:=index MOD 4=2
END SegmentInfo;
PROCEDURE ReadSegment*(im: Image; index,offset,n: INTEGER; VAR bytes: ARRAY OF BYTE);
 VAR s: Segment; i: INTEGER;
BEGIN
 ASSERT(im.sealed&(index>=0)&(index<im.count*4));
 s:=im.mods[index DIV 4].seg[index MOD 4];
 ASSERT((offset>=0)&(n>=0)&(offset<=s.size)&(n<=s.size-offset)&(n<=LEN(bytes)));
 FOR i:=0 TO n-1 DO bytes[i]:=s.bytes[offset+i] END
END ReadSegment;
PROCEDURE ExportOffset*(im: Image; IN module,name: Name): LONGINT;
 VAR m: Mod; e: Export; section: INTEGER;
BEGIN
 ASSERT(im.sealed); m:=Find(im,module); ASSERT(m#NIL); GetExport(m,name,0,e);
 IF e.kind=4 THEN section:=2 ELSE ASSERT(e.kind=3); section:=3 END;
 RETURN Base(m,section)+e.off-origin
END ExportOffset;
PROCEDURE NextFixup*(im: Image; VAR cursor: INTEGER; OUT site: LONGINT; OUT binding: Name): BOOLEAN;
 VAR i,k: INTEGER; s: Segment; flags: SET; f: Foreign;
BEGIN
 ASSERT(im.sealed&(cursor>=0)&(cursor<=im.count*moduleStride));
 WHILE cursor<im.count*moduleStride DO
  i:=cursor DIV stride; k:=cursor MOD stride;
  s:=im.mods[i DIV 4].seg[i MOD 4];
  IF k>=s.size THEN cursor:=(i+1)*stride
  ELSE
   flags:=S.VAL(SET,U(s.marks[k])); site:=cursor; INC(cursor);
   IF pointer IN flags THEN
    binding:="";
    IF external IN flags THEN
     f:=im.first;
     WHILE (f#NIL)&(f.site-origin#site) DO f:=f.next END;
     ASSERT(f#NIL); binding:=f.name
    END;
    RETURN TRUE
   END
  END
 END;
 RETURN FALSE
END NextFixup;

PROCEDURE Flush(VAR out: Output);
BEGIN
 IF out.pos>0 THEN out.writer.WriteBytes(out.bytes,0,out.pos); out.pos:=0 END
END Flush;
PROCEDURE Char(VAR out: Output; c: SHORTCHAR);
BEGIN
 out.bytes[out.pos]:=S.VAL(BYTE,c); INC(out.pos);
 IF out.pos=LEN(out.bytes) THEN Flush(out) END
END Char;
PROCEDURE Text(VAR out: Output; IN s: ARRAY OF SHORTCHAR);
 VAR i: INTEGER;
BEGIN FOR i:=0 TO LEN(s$)-1 DO Char(out,s[i]) END END Text;
PROCEDURE Ln(VAR out: Output);
BEGIN Char(out,0AX) END Ln;
PROCEDURE Number(VAR out: Output; n: LONGINT; radix: INTEGER);
 VAR s: ARRAY 24 OF SHORTCHAR; i,j,d: INTEGER;
BEGIN
 ASSERT(n>=0); i:=0;
 REPEAT
  d:=SHORT(n MOD radix); n:=n DIV radix;
  IF d<10 THEN s[i]:=SHORT(CHR(ORD("0")+d)) ELSE s[i]:=SHORT(CHR(ORD("a")+d-10)) END;
  INC(i)
 UNTIL n=0;
 FOR j:=i-1 TO 0 BY -1 DO Char(out,s[j]) END
END Number;
PROCEDURE Ident(VAR out: Output; IN name: Name; upper: BOOLEAN);
 VAR i,c: INTEGER;
BEGIN
 ASSERT(name[0]#0X);
 FOR i:=0 TO LEN(name$)-1 DO
  c:=ORD(name[i]);
  ASSERT((c>=65)&(c<=90) OR (c>=97)&(c<=122) OR (c>=48)&(c<=57) OR (c=95));
  IF upper & (c>=97)&(c<=122) THEN DEC(c,32) END;
  Char(out,SHORT(CHR(c)))
 END
END Ident;
PROCEDURE Macro(VAR out: Output; IN module,name: Name; adr: LONGINT);
BEGIN
 Text(out,"#define "); Ident(out,module,TRUE); Char(out,"_"); Ident(out,name,TRUE);
 Text(out," (image_base + 0x"); Number(out,adr-origin,16); Text(out,"ULL)"); Ln(out)
END Macro;
PROCEDURE ExportMacro(VAR out: Output; m: Mod; IN name: Name);
 VAR e: Export; p: LONGINT;
BEGIN
 GetExport(m,name,0,e);
 IF e.kind=4 THEN p:=Base(m,2) ELSE ASSERT(e.kind=3); p:=Base(m,3) END;
 Macro(out,m.name,name,p+e.off)
END ExportMacro;

PROCEDURE WriteHeader*(im: Image; fileName: Files.Name): BOOLEAN;
 VAR out: Output; f: Files.File; loc: Files.Locator; m,k: Mod; seg: Segment; item: Foreign;
     name: Name; i,j,l,n,res: INTEGER; flags: SET;
BEGIN
 Seal(im);
 loc:=Files.dir.This(""); f:=Files.dir.New(loc,Files.dontAsk);
 IF f=NIL THEN RETURN FALSE END;
 out.writer:=f.NewWriter(NIL); out.pos:=0; n:=0;
 FOR i:=0 TO im.count-1 DO
  FOR j:=0 TO 3 DO
   seg:=im.mods[i].seg[j]; Text(out,"static const unsigned char seg"); Number(out,n,10); Text(out,"[] = {"); Ln(out);
   IF seg.size=0 THEN Text(out,"0,"); Ln(out)
   ELSE
    FOR l:=0 TO seg.size-1 DO
     Number(out,U(seg.bytes[l]),10); Char(out,",");
     IF (l MOD 32=31) OR (l=seg.size-1) THEN Ln(out) END
    END
   END;
   Text(out,"};"); Ln(out); INC(n)
  END
 END;
 Text(out,"static const struct segment segments[] = {"); Ln(out); n:=0;
 FOR i:=0 TO im.count-1 DO
  FOR j:=0 TO 3 DO
   Text(out,"{0x"); Number(out,Base(im.mods[i],j)-origin,16);
   Text(out,"ULL, sizeof(seg"); Number(out,n,10); Text(out,"), seg"); Number(out,n,10); Text(out,", ");
   IF j=2 THEN Char(out,"1") ELSE Char(out,"0") END; Text(out,"},"); Ln(out); INC(n)
  END
 END;
 Text(out,"};"); Ln(out); Text(out,"static const struct foreign_fix foreign_fixes[] = {"); Ln(out);
 item:=im.first;
 WHILE item#NIL DO
  Text(out,"{0x"); Number(out,item.site-origin,16); Text(out,"ULL, "); Char(out,22X);
  Ident(out,item.name,FALSE); Char(out,22X); Text(out,"},"); Ln(out); item:=item.next
 END;
 Text(out,"};"); Ln(out); Text(out,"static const uintptr_t internal_fixes[] = {"); Ln(out);
 FOR i:=0 TO im.count-1 DO
  FOR j:=0 TO 3 DO
   seg:=im.mods[i].seg[j];
   FOR l:=0 TO seg.size-1 DO
    flags:=S.VAL(SET,U(seg.marks[l]));
    IF (pointer IN flags)&~(external IN flags) THEN
     Text(out,"0x"); Number(out,Base(im.mods[i],j)+l-origin,16); Text(out,"ULL,"); Ln(out)
    END
   END
  END
 END;
 Text(out,"};"); Ln(out); Text(out,"#define IMAGE_SIZE 0x"); Number(out,LONG(im.count)*moduleStride,16); Text(out,"ULL"); Ln(out);
 FOR i:=0 TO im.count-1 DO
  m:=im.mods[i]; name:="CODE"; Macro(out,m.name,name,Base(m,2)); name:="DESC"; Macro(out,m.name,name,Base(m,1))
 END;
 name:="NativeHeap"; m:=Find(im,name);
 IF m#NIL THEN name:="Main"; ExportMacro(out,m,name); name:="Finalized"; ExportMacro(out,m,name) END;
 name:="Kernel"; k:=Find(im,name); ASSERT(k#NIL);
 name:="bootInfo"; ExportMacro(out,k,name); name:="modList"; ExportMacro(out,k,name);
 name:="Collect"; ExportMacro(out,k,name); name:="UnloadMod"; ExportMacro(out,k,name);
 name:="ThisMod"; ExportMacro(out,k,name); name:="ThisObject"; ExportMacro(out,k,name);
 name:="GetLoaderResult"; ExportMacro(out,k,name);
 Text(out,"static const struct boot_module boot_modules[] = {"); Ln(out);
 FOR i:=0 TO im.count-1 DO
  m:=im.mods[i]; Text(out,"{0x"); Number(out,Base(m,1)-origin,16); Text(out,"ULL, 0x");
  Number(out,Base(m,2)-origin,16); Text(out,"ULL, "); Char(out,22X);
  Ident(out,m.name,FALSE); Char(out,22X); Text(out,"},"); Ln(out)
 END;
 Text(out,"};"); Ln(out); Flush(out); f.Register(fileName,"",Files.dontAsk,res); f.Close;
 RETURN res=0
END WriteHeader;
END DevCPLinkArm64.
