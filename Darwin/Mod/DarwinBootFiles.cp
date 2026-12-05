MODULE DarwinBootFiles;
(** Native Files directory. The process working directory is the OCF root.
    CP owns all objects; the OS bridge owns only descriptors and directory handles. *)
IMPORT S := SYSTEM, Files, Host := DarwinKernelLib;

TYPE
    Location = POINTER TO RECORD (Files.Locator) path: Files.Name; invalid: BOOLEAN END;
    DiskFile = POINTER TO RECORD (Files.File)
        fd,size: INTEGER; opened,writable,pending: BOOLEAN;
        loc: Location; temporary: Files.Name
    END;
    DiskReader = POINTER TO RECORD (Files.Reader) file: DiskFile; pos: INTEGER END;
    DiskWriter = POINTER TO RECORD (Files.Writer) file: DiskFile; pos: INTEGER END;
    Directory = POINTER TO RECORD (Files.Directory) END;
    Info = ARRAY 8 OF INTEGER;

PROCEDURE Append(VAR dest: ARRAY OF CHAR; IN part: ARRAY OF CHAR): BOOLEAN;
VAR i,j,n: INTEGER;
BEGIN
 i:=LEN(dest$); n:=LEN(part$);
 IF n>LEN(dest)-1-i THEN RETURN FALSE END;
 FOR j:=0 TO n-1 DO dest[i+j]:=part[j] END;
 dest[i+n]:=0X; RETURN TRUE
END Append;

PROCEDURE Join(VAR dest: ARRAY OF CHAR; IN tail: ARRAY OF CHAR): BOOLEAN;
VAR n: INTEGER;
BEGIN
 IF LEN(tail$)=0 THEN RETURN TRUE END;
 IF tail[0]="/" THEN dest:=""; RETURN Append(dest,tail) END;
 n:=LEN(dest$);
 IF (n>0)&(dest[n-1]#"/") THEN IF ~Append(dest,"/") THEN RETURN FALSE END END;
 RETURN Append(dest,tail)
END Join;

(* Inspect only valid locators owned by this directory implementation.
   Keep the private Location descriptor and its layout unchanged. *)
PROCEDURE IsHostLoc* (loc: Files.Locator): BOOLEAN;
BEGIN
 RETURN (loc#NIL) & (loc IS Location) & ~loc(Location).invalid
END IsHostLoc;

PROCEDURE GetLocatorPath* (loc: Files.Locator; OUT path: ARRAY OF CHAR): BOOLEAN;
BEGIN
 ASSERT(LEN(path)>0);
 path:="";
 IF ~IsHostLoc(loc) THEN RETURN FALSE END;
 RETURN Append(path,loc(Location).path)
END GetLocatorPath;

PROCEDURE Path(loc: Files.Locator; IN name: ARRAY OF CHAR; OUT path: Files.Name): BOOLEAN;
BEGIN
 IF (loc=NIL) OR ~(loc IS Location) THEN RETURN FALSE END;
 IF loc(Location).invalid THEN RETURN FALSE END;
 path:=loc(Location).path$; RETURN Join(path,name)
END Path;

PROCEDURE GetType(IN name: ARRAY OF CHAR; OUT type: Files.Type);
VAR i,j,n: INTEGER; ch: CHAR;
BEGIN
 type:=""; n:=LEN(name$); i:=n-1;
 WHILE (i>=0)&(name[i]#".")&(name[i]#"/") DO DEC(i) END;
 IF (i>0)&(name[i]=".") THEN
  INC(i); j:=0;
  WHILE (i<n)&(j<LEN(type)-1) DO
   ch:=name[i]; IF (ch>="A")&(ch<="Z") THEN ch:=CHR(ORD(ch)+32) END;
   type[j]:=ch; INC(i); INC(j)
  END; type[j]:=0X
 END
END GetType;

PROCEDURE FullName(IN name: Files.Name; IN type: Files.Type; OUT filename: Files.Name): BOOLEAN;
VAR i,n: INTEGER;
BEGIN
 filename:=name$; IF type="" THEN RETURN TRUE END;
 n:=LEN(filename$); i:=n-1;
 WHILE (i>=0)&(filename[i]#".")&(filename[i]#"/") DO DEC(i) END;
 IF (i>=0)&(filename[i]=".") THEN
  IF i=n-1 THEN RETURN Append(filename,type) ELSE RETURN TRUE END
 END;
 RETURN Append(filename,".") & Append(filename,type)
END FullName;

PROCEDURE (l: Location) This(IN path: ARRAY OF CHAR): Files.Locator;
VAR child: Location;
BEGIN
 NEW(child); child.path:=l.path$; child.invalid:=l.invalid;
 IF ~child.invalid & ~Join(child.path,path) THEN child.invalid:=TRUE END;
 IF child.invalid THEN child.res:=1 END; RETURN child
END This;

PROCEDURE (f: DiskFile) Length(): INTEGER;
BEGIN RETURN f.size END Length;
PROCEDURE (f: DiskFile) NewReader(old: Files.Reader): Files.Reader;
VAR r: DiskReader;
BEGIN
 ASSERT(f.opened,20);
 IF (old#NIL)&(old IS DiskReader) THEN r:=old(DiskReader) ELSE NEW(r) END;
 IF r.file#f THEN r.file:=f; r.pos:=0 END; r.eof:=FALSE; RETURN r
END NewReader;
PROCEDURE (f: DiskFile) NewWriter(old: Files.Writer): Files.Writer;
VAR w: DiskWriter;
BEGIN
 ASSERT(f.opened,20); ASSERT(f.writable,21);
 IF (old#NIL)&(old IS DiskWriter) THEN w:=old(DiskWriter) ELSE NEW(w) END;
 IF w.file#f THEN w.file:=f; w.pos:=f.size END; RETURN w
END NewWriter;
PROCEDURE (f: DiskFile) Flush;
BEGIN ASSERT(f.opened,20); IF f.writable THEN ASSERT(Host.FileSync(f.fd)=0,100) END END Flush;
PROCEDURE (f: DiskFile) Close;
VAR res: INTEGER;
BEGIN
 IF f.opened THEN Host.CloseRead(f.fd); f.opened:=FALSE END;
 IF f.pending THEN
  res:=Host.FileDelete(S.ADR(f.temporary[0]),LEN(f.temporary));
  f.pending:=FALSE
 END
END Close;
PROCEDURE (f: DiskFile) Register(name: Files.Name; type: Files.Type; ask: BOOLEAN; OUT res: INTEGER);
VAR filename,path: Files.Name; flag: INTEGER;
BEGIN
 ASSERT(f.opened & f.pending,20); ASSERT(name#"",21);
 IF ~FullName(name,type,filename) OR ~Path(f.loc,filename,path) THEN res:=1; RETURN END;
 res:=Host.FileSync(f.fd);
 IF res=0 THEN
  IF ask THEN flag:=1 ELSE flag:=0 END;
  res:=Host.FileMove(S.ADR(f.temporary[0]),LEN(f.temporary),S.ADR(path[0]),LEN(path),flag);
  IF res=0 THEN f.pending:=FALSE; f.Close END
 END
END Register;
PROCEDURE (f: DiskFile) FINALIZE-;
BEGIN f.Close END FINALIZE;

PROCEDURE (r: DiskReader) Base(): Files.File;
BEGIN RETURN r.file END Base;
PROCEDURE (r: DiskReader) Pos(): INTEGER;
BEGIN RETURN r.pos END Pos;
PROCEDURE (r: DiskReader) SetPos(pos: INTEGER);
BEGIN ASSERT(r.file.opened,25); ASSERT((pos>=0)&(pos<=r.file.size)); r.pos:=pos; r.eof:=FALSE END SetPos;
PROCEDURE (r: DiskReader) ReadByte(OUT x: BYTE);
BEGIN
 ASSERT(r.file.opened,25);
 IF r.pos<r.file.size THEN
  IF Host.ReadAt(r.file.fd,r.pos,S.ADR(x),1)=1 THEN INC(r.pos); RETURN END
 END; r.eof:=TRUE; x:=0
END ReadByte;
PROCEDURE (r: DiskReader) ReadBytes(VAR x: ARRAY OF BYTE; beg,len: INTEGER);
VAR n: INTEGER;
BEGIN
 ASSERT(r.file.opened,25); ASSERT((beg>=0)&(len>=0)&(beg<=LEN(x))&(len<=LEN(x)-beg));
 IF len>0 THEN
  n:=MIN(len,r.file.size-r.pos);
  IF n>0 THEN n:=Host.ReadAt(r.file.fd,r.pos,S.ADR(x[beg]),n); IF n>0 THEN INC(r.pos,n) END END;
  r.eof:=n#len
 END
END ReadBytes;

PROCEDURE (w: DiskWriter) Base(): Files.File;
BEGIN RETURN w.file END Base;
PROCEDURE (w: DiskWriter) Pos(): INTEGER;
BEGIN RETURN w.pos END Pos;
PROCEDURE (w: DiskWriter) SetPos(pos: INTEGER);
BEGIN ASSERT(w.file.opened,25); ASSERT((pos>=0)&(pos<=w.file.size)); w.pos:=pos END SetPos;
PROCEDURE (w: DiskWriter) WriteByte(x: BYTE);
BEGIN
 ASSERT(w.file.opened,25); ASSERT(w.pos<MAX(INTEGER));
 ASSERT(Host.FileWrite(w.file.fd,w.pos,S.ADR(x),1)=1,100);
 INC(w.pos); w.file.size:=MAX(w.pos,w.file.size)
END WriteByte;
PROCEDURE (w: DiskWriter) WriteBytes(IN x: ARRAY OF BYTE; beg,len: INTEGER);
BEGIN
 ASSERT(w.file.opened,25); ASSERT((beg>=0)&(len>=0)&(beg<=LEN(x))&(len<=LEN(x)-beg));
 ASSERT(len<=MAX(INTEGER)-w.pos);
 IF len>0 THEN
  ASSERT(Host.FileWrite(w.file.fd,w.pos,S.ADR(x[beg]),len)=len,100);
  INC(w.pos,len); w.file.size:=MAX(w.pos,w.file.size)
 END
END WriteBytes;

PROCEDURE (d: Directory) This(IN path: ARRAY OF CHAR): Files.Locator;
VAR l: Location;
BEGIN
 NEW(l); l.path:="";
 IF (path#"STANDARD:")&(path#"CUSTOM:") THEN
  IF ~Append(l.path,path) THEN l.invalid:=TRUE; l.res:=1 END
 END; RETURN l
END This;
PROCEDURE (d: Directory) Old(loc: Files.Locator; name: Files.Name; shared: BOOLEAN): Files.File;
VAR f: DiskFile; path: Files.Name; fd,size,flag: INTEGER; type: Files.Type;
BEGIN
 ASSERT(loc#NIL,20); ASSERT(name#"",21);
 IF ~Path(loc,name,path) THEN loc.res:=1; RETURN NIL END;
 IF shared THEN flag:=1 ELSE flag:=0 END;
 fd:=Host.FileOpen(S.ADR(path[0]),LEN(path),flag,size);
 IF fd<0 THEN loc.res:=-fd; RETURN NIL END;
 NEW(f); f.fd:=fd; f.size:=size; f.opened:=TRUE; f.writable:=~shared;
 GetType(name,type); f.InitType(type); loc.res:=0; RETURN f
END Old;
PROCEDURE (d: Directory) GetFileName(name: Files.Name; type: Files.Type; OUT filename: Files.Name);
BEGIN ASSERT(FullName(name,type,filename)) END GetFileName;
PROCEDURE (d: Directory) New(loc: Files.Locator; ask: BOOLEAN): Files.File;
VAR f: DiskFile; path: Files.Name; fd: INTEGER;
BEGIN
 ASSERT(loc#NIL,20);
 IF ~Path(loc,"",path) THEN loc.res:=1; RETURN NIL END;
 NEW(f); fd:=Host.FileNew(S.ADR(path[0]),LEN(path),S.ADR(f.temporary[0]),LEN(f.temporary),0);
 IF fd<0 THEN loc.res:=-fd; RETURN NIL END;
 f.fd:=fd; f.opened:=TRUE; f.writable:=TRUE; f.pending:=TRUE; f.loc:=loc(Location); loc.res:=0; RETURN f
END New;
PROCEDURE (d: Directory) Temp(): Files.File;
VAR f: DiskFile; fd: INTEGER; path: Files.Name;
BEGIN
 NEW(f); path:=""; fd:=Host.FileNew(S.ADR(path[0]),LEN(path),S.ADR(f.temporary[0]),LEN(f.temporary),1);
 IF fd<0 THEN RETURN NIL END;
 f.fd:=fd; f.opened:=TRUE; f.writable:=TRUE; RETURN f
END Temp;
PROCEDURE (d: Directory) Delete(loc: Files.Locator; name: Files.Name);
VAR path: Files.Name;
BEGIN
 ASSERT(loc#NIL,20); IF Path(loc,name,path) THEN loc.res:=Host.FileDelete(S.ADR(path[0]),LEN(path)) ELSE loc.res:=1 END
END Delete;
PROCEDURE (d: Directory) Rename(loc: Files.Locator; old,new: Files.Name; ask: BOOLEAN);
VAR a,b: Files.Name; flag: INTEGER;
BEGIN
 ASSERT(loc#NIL,20); IF ask THEN flag:=1 ELSE flag:=0 END;
 IF Path(loc,old,a)&Path(loc,new,b) THEN loc.res:=Host.FileMove(S.ADR(a[0]),LEN(a),S.ADR(b[0]),LEN(b),flag)
 ELSE loc.res:=1 END
END Rename;
PROCEDURE (d: Directory) SameFile(loc0: Files.Locator; name0: Files.Name; loc1: Files.Locator; name1: Files.Name): BOOLEAN;
VAR a,b: Files.Name;
BEGIN
 IF Path(loc0,name0,a)&Path(loc1,name1,b) THEN RETURN Host.FileSame(S.ADR(a[0]),LEN(a),S.ADR(b[0]),LEN(b))#0 END;
 RETURN FALSE
END SameFile;
PROCEDURE (d: Directory) FileList(loc: Files.Locator): Files.FileInfo;
VAR path,name: Files.Name; handle:S.ADDRESS; v: Info; kind: INTEGER; head,item,prev,cur: Files.FileInfo;
BEGIN
 ASSERT(loc#NIL,20); IF ~Path(loc,"",path) THEN loc.res:=1; RETURN NIL END;
 handle:=Host.DirOpen(S.ADR(path[0]),LEN(path)); IF handle=0 THEN loc.res:=2; RETURN NIL END;
 kind:=Host.DirNext(handle,S.ADR(name[0]),LEN(name),S.ADR(v[0]));
 WHILE kind>0 DO
  IF kind=1 THEN
   NEW(item); item.name:=name$; item.length:=v[0]; GetType(name,item.type); item.attr:=S.VAL(SET,v[1]);
   item.modified.year:=v[2]; item.modified.month:=v[3]; item.modified.day:=v[4];
   item.modified.hour:=v[5]; item.modified.minute:=v[6]; item.modified.second:=v[7];
   prev:=NIL; cur:=head;
   WHILE (cur#NIL)&(cur.name<item.name) DO prev:=cur; cur:=cur.next END;
   item.next:=cur; IF prev=NIL THEN head:=item ELSE prev.next:=item END
  END;
  kind:=Host.DirNext(handle,S.ADR(name[0]),LEN(name),S.ADR(v[0]))
 END;
 Host.DirClose(handle); IF kind<0 THEN loc.res:=5 ELSE loc.res:=0 END; RETURN head
END FileList;
PROCEDURE (d: Directory) LocList(loc: Files.Locator): Files.LocInfo;
VAR path,name: Files.Name; handle:S.ADDRESS; v: Info; kind: INTEGER; head,item,prev,cur: Files.LocInfo;
BEGIN
 ASSERT(loc#NIL,20); IF ~Path(loc,"",path) THEN loc.res:=1; RETURN NIL END;
 handle:=Host.DirOpen(S.ADR(path[0]),LEN(path)); IF handle=0 THEN loc.res:=2; RETURN NIL END;
 kind:=Host.DirNext(handle,S.ADR(name[0]),LEN(name),S.ADR(v[0]));
 WHILE kind>0 DO
  IF kind=2 THEN
   NEW(item); item.name:=name$; item.attr:=S.VAL(SET,v[1]);
   prev:=NIL; cur:=head;
   WHILE (cur#NIL)&(cur.name<item.name) DO prev:=cur; cur:=cur.next END;
   item.next:=cur; IF prev=NIL THEN head:=item ELSE prev.next:=item END
  END;
  kind:=Host.DirNext(handle,S.ADR(name[0]),LEN(name),S.ADR(v[0]))
 END;
 Host.DirClose(handle); IF kind<0 THEN loc.res:=5 ELSE loc.res:=0 END; RETURN head
END LocList;
PROCEDURE Init;
VAR d: Directory;
BEGIN NEW(d); Files.SetDir(d) END Init;
BEGIN Init
END DarwinBootFiles.
