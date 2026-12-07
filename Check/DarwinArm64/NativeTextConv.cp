MODULE NativeTextConv;
IMPORT NativeTestFonts, StdWindows, Files, Stores, TextModels, TextViews, StdTextConv,
       Converters, LinDialogPaths, Kernel, DevCompiler, DevCompilerLog;
PROCEDURE Byte(w: Files.Writer; x: INTEGER);
BEGIN ASSERT((x>=0)&(x<=255)); w.WriteByte(SHORT(SHORT((x+128) MOD 256-128))) END Byte;
PROCEDURE From(IN a: ARRAY OF INTEGER; n: INTEGER): Files.File;
 VAR f: Files.File; w: Files.Writer; i: INTEGER;
BEGIN
 f:=Files.dir.Temp(); ASSERT(f#NIL); w:=f.NewWriter(NIL);
 FOR i:=0 TO n-1 DO Byte(w,a[i]) END; RETURN f
END From;
PROCEDURE CheckBytes(f: Files.File; IN a: ARRAY OF INTEGER; n: INTEGER);
 VAR r: Files.Reader; b: BYTE; i: INTEGER;
BEGIN
 ASSERT(f.Length()=n); r:=f.NewReader(NIL);
 FOR i:=0 TO n-1 DO r.ReadByte(b); ASSERT(~r.eof & (b MOD 256=a[i])) END;
 r.ReadByte(b); ASSERT(r.eof)
END CheckBytes;
PROCEDURE Check(s: Stores.Store; IN a: ARRAY OF CHAR; n: INTEGER);
 VAR t: TextModels.Model; r: TextModels.Reader; i: INTEGER; ch: CHAR;
BEGIN
 ASSERT(s IS TextViews.View); t:=s(TextViews.View).ThisModel();
 ASSERT(t.Length()=n); r:=t.NewReader(NIL); r.SetPos(0);
 FOR i:=0 TO n-1 DO r.ReadChar(ch); ASSERT(ch=a[i]) END
END Check;
PROCEDURE Run*;
 VAR a: ARRAY 64 OF INTEGER; chars: ARRAY 10 OF CHAR; f,g: Files.File;
     s: Stores.Store; t: TextModels.Model;
     tr: TextModels.Reader; ch: CHAR; loc: Files.Locator; name: Files.Name;
     conv: Converters.Converter; res,i: INTEGER; error: BOOLEAN;
     m: Kernel.Module; cmd: Kernel.Command;
BEGIN
 StdWindows.Init;
 (* UTF-8 BOM, CRLF/CR/LF, Hungarian text, 4-byte scalar. *)
 a[0]:=239; a[1]:=187; a[2]:=191; a[3]:=65; a[4]:=13; a[5]:=10;
 a[6]:=197; a[7]:=145; a[8]:=13; a[9]:=195; a[10]:=161; a[11]:=10;
 a[12]:=240; a[13]:=159; a[14]:=152; a[15]:=128;
 f:=From(a,16); StdTextConv.ImportUtf8(f,s); f.Close;
 chars[0]:="A"; chars[1]:=0DX; chars[2]:=0151X; chars[3]:=0DX;
 chars[4]:=0E1X; chars[5]:=0DX; chars[6]:="?";
 Check(s,chars,7);
 g:=Files.dir.Temp(); StdTextConv.ExportUtf8(s,g);
 a[0]:=65; a[1]:=10; a[2]:=197; a[3]:=145; a[4]:=10;
 a[5]:=195; a[6]:=161; a[7]:=10; a[8]:=63; CheckBytes(g,a,9); g.Close;
 DevCompilerLog.String("UTF-8 BOM, CR/LF, BMP and supplementary fallback OK"); DevCompilerLog.Ln;
 (* Malformed UTF-8 falls back to the original Windows decoder. *)
 a[0]:=192; a[1]:=128; f:=From(a,2); StdTextConv.ImportUtf8(f,s); f.Close;
 chars[0]:=0C0X; chars[1]:=20ACX; Check(s,chars,2);
 a[0]:=226; a[1]:=130; f:=From(a,2); StdTextConv.ImportUtf8(f,s); f.Close;
 chars[0]:=0E2X; chars[1]:=201AX; Check(s,chars,2);
 a[0]:=237; a[1]:=160; a[2]:=128; f:=From(a,3); StdTextConv.ImportUtf8(f,s); f.Close;
 chars[0]:=0EDX; chars[1]:=0A0X; chars[2]:=20ACX; Check(s,chars,3);
 a[0]:=240; a[1]:=159; a[2]:=65; a[3]:=128; f:=From(a,4); StdTextConv.ImportUtf8(f,s); f.Close;
 chars[0]:=0F0X; chars[1]:=0178X; chars[2]:="A"; chars[3]:=20ACX; Check(s,chars,4);
 f:=From(a,0); StdTextConv.ImportUtf8(f,s); f.Close; Check(s,chars,0);
 DevCompilerLog.String("Malformed UTF-8, truncation, surrogate and empty input OK"); DevCompilerLog.Ln;
 (* Legacy ANSI, DOS and tab conversion. *)
 a[0]:=128; a[1]:=129; a[2]:=13; a[3]:=10; a[4]:=65; f:=From(a,5);
 StdTextConv.ImportText(f,s); f.Close;
 chars[0]:=20ACX; chars[1]:=0EF81X; chars[2]:=0DX; chars[3]:="A"; Check(s,chars,4);
 g:=Files.dir.Temp(); StdTextConv.ExportText(s,g); CheckBytes(g,a,5); g.Close;
 a[0]:=130; a[1]:=10; a[2]:=65; f:=From(a,3); StdTextConv.ImportDosText(f,s); f.Close;
 chars[0]:=0E9X; chars[1]:=0DX; chars[2]:="A"; Check(s,chars,3);
 a[0]:=32; a[1]:=32; a[2]:=65; f:=From(a,3); StdTextConv.ImportTabText(f,s); f.Close;
 chars[0]:=09X; chars[1]:="A"; Check(s,chars,2);
 g:=Files.dir.Temp(); StdTextConv.ExportTabText(s,g); CheckBytes(g,a,3); g.Close;
 (* UTF-16 big endian, BOM, original export little endian. *)
 a[0]:=254; a[1]:=255; a[2]:=1; a[3]:=81; a[4]:=0; a[5]:=65;
 f:=From(a,6); StdTextConv.ImportUnicode(f,s); f.Close;
 chars[0]:=0151X; chars[1]:="A"; Check(s,chars,2);
 g:=Files.dir.Temp(); StdTextConv.ExportUnicode(s,g);
 a[0]:=255; a[1]:=254; a[2]:=81; a[3]:=1; a[4]:=65; a[5]:=0;
 CheckBytes(g,a,6); g.Close;
 a[0]:=255; a[1]:=254; a[2]:=65; a[3]:=0; a[4]:=88;
 f:=From(a,5); StdTextConv.ImportUnicode(f,s); f.Close;
 chars[0]:="A"; Check(s,chars,1);
 DevCompilerLog.String("ANSI, DOS, tab and UTF-16 converters OK"); DevCompilerLog.Ln;
 (* Hex import uses original address, hexadecimal and ASCII columns. *)
 a[0]:=65; a[1]:=0; a[2]:=255; f:=From(a,3); StdTextConv.ImportHex(f,s); f.Close;
 ASSERT(s IS TextViews.View); t:=s(TextViews.View).ThisModel(); tr:=t.NewReader(NIL);
 tr.SetPos(0); tr.ReadChar(ch); ASSERT(ch="[");
 FOR i:=0 TO 7 DO tr.ReadChar(ch); ASSERT(ch="0") END;
 tr.ReadChar(ch); ASSERT(ch="]");
 tr.SetPos(t.Length()-3); tr.ReadChar(ch); ASSERT(ch="A");
 tr.ReadChar(ch); ASSERT(ch=08FX); tr.ReadChar(ch); ASSERT(ch=0FFX);
 DevCompilerLog.String("Hexadecimal view address and character column OK"); DevCompilerLog.Ln;
 (* Reflective Converters dispatch of a real .cp then native compilation. *)
 loc:=Files.dir.This(""); name:="NativeTextConvSource.cp";
 f:=Files.dir.New(loc,FALSE); ASSERT(f#NIL);
 t:=TextModels.dir.NewFromString("MODULE DevTextConvSource; PROCEDURE Check*; BEGIN ASSERT(7*6=42) END Check; END DevTextConvSource.");
 s:=TextViews.dir.New(t); StdTextConv.ExportUtf8(s,f); f.Register(name,"",FALSE,res); ASSERT(res=0); f.Close;
 StdTextConv.Install;
 conv:=NIL; LinDialogPaths.FindConverter(name,conv); ASSERT(conv#NIL);
 Converters.Import(loc,name,conv,s);
 ASSERT((conv#NIL)&(s IS TextViews.View));
 t:=s(TextViews.View).ThisModel(); DevCompiler.CompileText(t,0,error); ASSERT(~error);
 m:=Kernel.ThisMod("DevTextConvSource"); ASSERT(m#NIL); cmd:=Kernel.ThisCommand(m,"Check"); ASSERT(cmd#NIL); cmd();
 name:="NativeTextConvExport.cp"; Converters.Export(loc,name,conv,s); ASSERT(loc.res=0);
 f:=Files.dir.Old(loc,name,TRUE); ASSERT(f#NIL); ASSERT(f.Length()=t.Length()); f.Close;
 (* Existing document save may replace; the original Export must not. *)
 s:=TextViews.dir.New(TextModels.dir.NewFromString("new"));
 Converters.Export(loc,name,conv,s); ASSERT(loc.res#0);
 f:=Files.dir.Old(loc,name,TRUE); ASSERT(f#NIL); ASSERT(f.Length()=t.Length()); f.Close;
 Converters.ExportWithPolicy(loc,name,conv,s,Files.dontAsk); ASSERT(loc.res=0);
 f:=Files.dir.Old(loc,name,TRUE); ASSERT(f#NIL);
 a[0]:=110; a[1]:=101; a[2]:=119; CheckBytes(f,a,3); f.Close;
 (* Restore original content for the runner's byte comparison. *)
 Converters.ExportWithPolicy(loc,name,conv,TextViews.dir.New(t),Files.dontAsk); ASSERT(loc.res=0);
 DevCompilerLog.String("Existing document replacement and no-overwrite protection OK"); DevCompilerLog.Ln;
 Kernel.Collect;
 DevCompilerLog.String("Reflective .cp import, native editor compilation, export and GC OK"); DevCompilerLog.Ln
END Run;
END NativeTextConv.
