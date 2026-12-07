MODULE NativeLinClipboard;
IMPORT SYSTEM, Kernel, TextModels, TextViews, LinClipboard, StdCmds,
 Gtk:=LinGtk2Gtk, GLib:=LinGtk2GLib, Native:=LinClipboardNative, Log:=DevCompilerLog;
PROCEDURE Run*;
 VAR v: TextViews.View; t: TextModels.Model;
 s,back: POINTER TO ARRAY OF CHAR; utf: POINTER TO ARRAY OF SHORTCHAR;
 target: Native.Target; raw: Gtk.GtkSelectionData; marker: SHORTCHAR; markerIndex: INTEGER; lines: ARRAY 4 OF SHORTCHAR;
BEGIN
 Log.String("Clipboard install"); Log.Ln;
 LinClipboard.Install; ASSERT(StdCmds.clipboardHook#NIL);
 Log.String("Clipboard layout"); Log.Ln;
 Log.Int(SIZE(Gtk.GtkSelectionData)); Log.Ln;
 ASSERT(SIZE(Gtk.GtkSelectionData)=56);
 ASSERT(SIZE(Native.Target)=16);
 ASSERT(SYSTEM.ADR(target.flags)-SYSTEM.ADR(target)=8);
 ASSERT(SYSTEM.ADR(target.info)-SYSTEM.ADR(target)=12);
 ASSERT(SYSTEM.ADR(raw.display)-SYSTEM.ADR(raw)=48);
 ASSERT(SYSTEM.ADR(raw.data)-SYSTEM.ADR(raw)=32);
 ASSERT(SYSTEM.ADR(raw.length)-SYSTEM.ADR(raw)=40);
 ASSERT(SYSTEM.ADR(raw.format)-SYSTEM.ADR(raw)=24);
 Log.String("Clipboard model"); Log.Ln;
 t:=TextModels.dir.NewFromString("árvíztűrő tükörfúrógép");
 v:=TextViews.dir.New(t);
 Log.String("Clipboard export text"); Log.Ln;
 s:=LinClipboard.ExportText(v); ASSERT(s$="árvíztűrő tükörfúrógép");
 Log.String("Clipboard export UTF-8"); Log.Ln;
 utf:=LinClipboard.ExportUtf8(s^); ASSERT(utf#NIL);
 Log.String("Clipboard decode UTF-8"); Log.Ln;
 back:=LinClipboard.AtoD(utf^,LinClipboard.targetUTF8_STRING);
 ASSERT(back$=s$);
 Log.String("Clipboard line ending"); Log.Ln;
 lines[0]:="a"; lines[1]:=0AX; lines[2]:="b"; lines[3]:=0X;
 back:=LinClipboard.AtoD(lines,LinClipboard.targetUTF8_STRING);
 ASSERT((back[0]="a")&(back[1]=0DX)&(back[2]="b")&(back[3]=0X));
 Log.String("Clipboard escaped Unicode"); Log.Ln;
 back:=LinClipboard.AtoD("\u0151",LinClipboard.targetSTRING); ASSERT((back[0]=0151X)&(back[1]=0X));
 Log.String("Clipboard empty"); Log.Ln;
 back:=LinClipboard.AtoD("",LinClipboard.targetUTF8_STRING); ASSERT(back[0]=0X);
 Log.String("Clipboard selection data"); Log.Ln;
 raw.data:=NIL; raw.length:=0;
 Gtk.gtk_selection_data_set(raw,LinClipboard.targetUTF8_STRING,8,utf^,LEN(utf$));
 ASSERT((raw.data#NIL)&(raw.length=LEN(utf$))&(raw.format=8));
 ASSERT(raw.type=LinClipboard.targetUTF8_STRING);
 SYSTEM.GET(SYSTEM.VAL(SYSTEM.ADDRESS,raw.data),marker);
 ASSERT(marker=0C3X);
 SYSTEM.GET(SYSTEM.VAL(SYSTEM.ADDRESS,raw.data)+1,marker); ASSERT(marker=0A1X);
 GLib.g_free(SYSTEM.VAL(SYSTEM.ADDRESS,raw.data));
 Log.String("Clipboard snapshot and selection callback"); Log.Ln;
 LinClipboard.Remember(v,100,80,TRUE);
 t.Delete(0,t.Length()); ASSERT(t.Length()=0);
 Kernel.Collect;
 raw.data:=NIL; raw.length:=0; raw.target:=LinClipboard.targetUTF8_STRING;
 LinClipboard.ConvertCopyData(raw);
 ASSERT((raw.data#NIL)&(raw.length=LEN(utf$)));
 FOR markerIndex:=0 TO raw.length-1 DO
  SYSTEM.GET(SYSTEM.VAL(SYSTEM.ADDRESS,raw.data)+markerIndex,marker);
  ASSERT(marker=utf[markerIndex])
 END;
 GLib.g_free(SYSTEM.VAL(SYSTEM.ADDRESS,raw.data));
 LinClipboard.ClearSnapshot;
 raw.data:=NIL; raw.length:=0;
 LinClipboard.ConvertCopyData(raw);
 ASSERT((raw.data=NIL)&(raw.length=0));
 Log.String("Clipboard GC"); Log.Ln;
 Kernel.Collect; ASSERT(s$="árvíztűrő tükörfúrógép");
 Log.String("Original LinClipboard: text export, UTF-8, escaped Unicode, snapshot, clear and LP64 selection data OK"); Log.Ln
END Run;
END NativeLinClipboard.
