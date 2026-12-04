MODULE DarwinBootFiles;
(** Read-only bootstrap directory for original StdLoader. The process working
    directory is the OCF root. Mutating Files operations are unsupported. *)
IMPORT S := SYSTEM, Files, Host := DarwinKernelLib;

TYPE
    Location = POINTER TO RECORD (Files.Locator) path: Files.Name END;
    ReadFile = POINTER TO RECORD (Files.File) fd,size: INTEGER; opened: BOOLEAN END;
    ReadReader = POINTER TO RECORD (Files.Reader) file: ReadFile; pos: INTEGER END;
    Directory = POINTER TO RECORD (Files.Directory) END;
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
 n:=LEN(dest$);
 IF (n>0)&(dest[n-1]#"/") THEN IF ~Append(dest,"/") THEN RETURN FALSE END END;
 RETURN Append(dest,tail)
END Join;

PROCEDURE (l: Location) This(IN path: ARRAY OF CHAR): Files.Locator;
VAR child: Location;
BEGIN
 NEW(child); child.path:=l.path$; child.res:=l.res;
 IF (child.res=0)&~Join(child.path,path) THEN child.res:=1 END; RETURN child
END This;

PROCEDURE (f: ReadFile) Length(): INTEGER;
BEGIN RETURN f.size END Length;
PROCEDURE (f: ReadFile) NewReader(old: Files.Reader): Files.Reader;
VAR r: ReadReader;
BEGIN NEW(r); r.file:=f; r.pos:=0; RETURN r END NewReader;
PROCEDURE (f: ReadFile) NewWriter(old: Files.Writer): Files.Writer;
BEGIN HALT(20); RETURN NIL END NewWriter;
PROCEDURE (f: ReadFile) Flush;
BEGIN HALT(20) END Flush;
PROCEDURE (f: ReadFile) Register(name: Files.Name; type: Files.Type; ask: BOOLEAN; OUT res: INTEGER);
BEGIN HALT(20) END Register;
PROCEDURE (f: ReadFile) Close;
BEGIN IF f.opened THEN Host.CloseRead(f.fd); f.opened:=FALSE END END Close;
PROCEDURE (f: ReadFile) FINALIZE-;
BEGIN f.Close END FINALIZE;

PROCEDURE (r: ReadReader) Base(): Files.File;
BEGIN RETURN r.file END Base;
PROCEDURE (r: ReadReader) Pos(): INTEGER;
BEGIN RETURN r.pos END Pos;
PROCEDURE (r: ReadReader) SetPos(pos: INTEGER);
BEGIN ASSERT((pos>=0)&(pos<=r.file.size)); r.pos:=pos; r.eof:=FALSE END SetPos;
PROCEDURE (r: ReadReader) ReadByte(OUT x: BYTE);
BEGIN
 IF r.file.opened & (r.pos<r.file.size) THEN
  IF Host.ReadAt(r.file.fd,r.pos,S.ADR(x),1)=1 THEN INC(r.pos); RETURN END
 END; r.eof:=TRUE; x:=0
END ReadByte;
PROCEDURE (r: ReadReader) ReadBytes(VAR x: ARRAY OF BYTE; beg,len: INTEGER);
BEGIN
 ASSERT((beg>=0)&(len>=0)&(beg<=LEN(x))&(len<=LEN(x)-beg));
 IF len>0 THEN
  IF r.file.opened & (len<=r.file.size-r.pos) &
    (Host.ReadAt(r.file.fd,r.pos,S.ADR(x[beg]),len)=len) THEN INC(r.pos,len); RETURN END;
  r.eof:=TRUE
 END
END ReadBytes;

PROCEDURE (d: Directory) This(IN path: ARRAY OF CHAR): Files.Locator;
VAR l: Location;
BEGIN NEW(l); l.path:=""; IF ~Append(l.path,path) THEN l.res:=1 END; RETURN l END This;
PROCEDURE (d: Directory) Old(loc: Files.Locator; name: Files.Name; shared: BOOLEAN): Files.File;
VAR f: ReadFile; path: Files.Name; fd,size: INTEGER;
BEGIN
 IF (loc=NIL) OR (loc.res#0) THEN RETURN NIL END;
 path:=loc(Location).path$; IF ~Join(path,name) THEN RETURN NIL END;
 fd:=Host.OpenRead(S.ADR(path[0]),LEN(path),size);
 IF fd<0 THEN RETURN NIL END;
 NEW(f); f.fd:=fd; f.size:=size; f.opened:=TRUE; RETURN f
END Old;
PROCEDURE (d: Directory) GetFileName(name: Files.Name; type: Files.Type; OUT filename: Files.Name);
VAR i,j: INTEGER;
BEGIN
 filename:=name$; i:=LEN(filename$); ASSERT(i+1+LEN(type$)<LEN(filename));
 filename[i]:="."; INC(i); j:=0;
 WHILE type[j]#0X DO filename[i]:=type[j]; INC(i); INC(j) END;
 filename[i]:=0X
END GetFileName;
PROCEDURE (d: Directory) New(loc: Files.Locator; ask: BOOLEAN): Files.File;
BEGIN HALT(20); RETURN NIL END New;
PROCEDURE (d: Directory) Temp(): Files.File;
BEGIN HALT(20); RETURN NIL END Temp;
PROCEDURE (d: Directory) Delete(loc: Files.Locator; name: Files.Name);
BEGIN HALT(20) END Delete;
PROCEDURE (d: Directory) Rename(loc: Files.Locator; old,new: Files.Name; ask: BOOLEAN);
BEGIN HALT(20) END Rename;
PROCEDURE (d: Directory) SameFile(loc0: Files.Locator; name0: Files.Name; loc1: Files.Locator; name1: Files.Name): BOOLEAN;
BEGIN HALT(20); RETURN FALSE END SameFile;
PROCEDURE (d: Directory) FileList(loc: Files.Locator): Files.FileInfo;
BEGIN HALT(20); RETURN NIL END FileList;
PROCEDURE (d: Directory) LocList(loc: Files.Locator): Files.LocInfo;
BEGIN HALT(20); RETURN NIL END LocList;
PROCEDURE Init;
VAR d: Directory;
BEGIN NEW(d); Files.SetDir(d) END Init;
BEGIN Init
END DarwinBootFiles.
