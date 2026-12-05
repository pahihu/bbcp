MODULE NativeTextRender;
IMPORT S:=SYSTEM, C:=DarwinCairoNative, P:=DarwinHostPorts, DarwinHostFonts,
 NativeTestCall, Ports, Fonts, Views, TextViews, TextModels, TextControllers, Controllers, Documents, DevCompilerLog;
CONST width=480; height=200;
PROCEDURE Run*;
 VAR surface,cr,data: S.ADDRESS; port: P.Port; root: Views.RootFrame;
 t: TextModels.Model; v: TextViews.View; doc: Documents.Document;
 x,y,stride,pixel,ink,dark,l,top,r,b,i,j,mode: INTEGER;
 font: Fonts.Font; face: Fonts.Typeface; wide: ARRAY 12 OF CHAR;
 short: ARRAY 12 OF SHORTCHAR; loc: TextViews.Location; ctrl: TextControllers.Controller;
 before: POINTER TO ARRAY OF INTEGER; edit: Controllers.EditMsg; focus: Views.View; reader: TextModels.Reader; ch: CHAR; oldLen: INTEGER; rd,other: Ports.Rider; path: ARRAY 64 OF SHORTCHAR;
BEGIN
 surface:=C.ImageSurface(C.argb32,width,height); ASSERT(C.SurfaceStatus(surface)=0);
 cr:=C.Create(surface); ASSERT(C.Status(cr)=0); C.SourceRGB(cr,1.0,1.0,1.0); C.Paint(cr);
 port:=P.Attach(cr,width,height);
 rd:=port.NewRider(); other:=port.NewRider();
 rd.SetRect(10,10,20,20); rd.Move(5,5); rd.GetRect(l,top,r,b);
 ASSERT((l=15)&(top=15)&(r=25)&(b=25));
 rd.DrawRect(0,0,width,height,Ports.fill,Ports.red);
 other.GetRect(l,top,r,b); ASSERT((l=0)&(top=0)&(r=width)&(b=height));
 C.SurfaceFlush(surface); data:=C.ImageData(surface); stride:=C.ImageStride(surface);
 S.GET(data+LONG(stride)*16+4L*16,pixel); ASSERT(pixel=0FFFF0000H);
 S.GET(data+LONG(stride)*14+4L*16,pixel); ASSERT(pixel=-1);
 S.GET(data+LONG(stride)*16+4L*25,pixel); ASSERT(pixel=-1);
 other.DrawRect(0,0,width,height,Ports.fill,Ports.white);
 face:="Sans"; font:=Fonts.dir.This(face,18*Ports.point,{},Fonts.normal);
 wide:="office"; short:="office";
 FOR i:=0 TO 6 DO
  j:=other.CharPos(10,i,wide,font);
  ASSERT(other.CharIndex(10,j,wide,font)=i);
  ASSERT(other.SCharPos(10,i,short,font)=j);
  ASSERT(other.SCharIndex(10,j,short,font)=i)
 END;
 ASSERT(other.CharIndex(10,-100,wide,font)=0);
 ASSERT(other.CharIndex(10,1000,wide,font)=6);
 wide:="A  B"; wide[1]:=0D83DX; wide[2]:=0DE00X;
 ASSERT(other.CharPos(0,1,wide,font)=other.CharPos(0,2,wide,font));
 j:=other.CharPos(0,3,wide,font); ASSERT(other.CharIndex(0,j,wide,font)=3);
 wide:="A B"; wide[1]:=0D800X;
 j:=other.CharPos(0,2,wide,font); ASSERT(other.CharIndex(0,j,wide,font)=2);
 wide:=""; ASSERT(other.CharIndex(0,500,wide,font)=0); ASSERT(other.CharPos(0,0,wide,font)=0);
 wide:="e x"; wide[1]:=0301X;
 j:=other.CharPos(0,2,wide,font); ASSERT(other.CharIndex(0,j,wide,font)=2);
 (* A clipped outline must not grow a border at the clipping edge. *)
 rd.MarkRect(0,0,width,height,1,Ports.invert,TRUE); C.SurfaceFlush(surface);
 S.GET(data+LONG(stride)*15+4L*15,pixel); ASSERT(pixel=-1);
 FOR mode:=Ports.invert TO Ports.dim75 DO
  rd.MarkRect(0,0,width,height,Ports.fill,mode,TRUE);
  C.SurfaceFlush(surface);
  S.GET(data+LONG(stride)*14+4L*16,pixel); ASSERT(pixel=-1);
  S.GET(data+LONG(stride)*16+4L*16,pixel); ASSERT(pixel=0FF000000H);
  rd.MarkRect(0,0,width,height,Ports.fill,mode,FALSE);
  C.SurfaceFlush(surface);
  FOR y:=15 TO 24 DO FOR x:=15 TO 24 DO
   S.GET(data+LONG(stride)*y+4L*x,pixel); ASSERT(pixel=-1)
  END END
 END;
 t:=TextModels.dir.NewFromString("Original BlackBox TextView on ARM64");
 v:=TextViews.dir.New(t); doc:=Documents.dir.New(v,width*Ports.point,height*Ports.point);
 NEW(root); root.ConnectTo(port); Views.SetRoot(root,v,FALSE,{}); Views.AdaptRoot(root);
 Views.RestoreRoot(root,0,0,width*Ports.point,height*Ports.point);
 C.SurfaceFlush(surface); data:=C.ImageData(surface); stride:=C.ImageStride(surface);
 ink:=0; dark:=0;
 FOR y:=0 TO height-1 DO
  FOR x:=0 TO width-1 DO
   S.GET(data+LONG(stride)*y+4L*x,pixel); IF pixel#-1 THEN INC(ink) END; IF pixel=0FF000000H THEN INC(dark) END
  END
 END;
 ASSERT((ink>100)&(ink<width*height DIV 4)&(dark>10));
 path:="NativeTextRender.png"; ASSERT(C.WritePNG(surface,S.ADR(path))=0);
 NEW(before,width*height);
 FOR y:=0 TO height-1 DO FOR x:=0 TO width-1 DO
  S.GET(data+LONG(stride)*y+4L*x,pixel); before[y*width+x]:=pixel
 END END;
 ctrl:=v.ThisController()(TextControllers.Controller);
 v.GetThisLocation(root,3,loc);
 ASSERT(v.ThisPos(root,loc.x,loc.y+loc.asc DIV 2)=3);
 Views.SetRoot(root,v,TRUE,{});
 ctrl.SetCaret(3); ctrl.MarkCaret(root,TRUE); C.SurfaceFlush(surface);
 ink:=0;
 FOR y:=0 TO height-1 DO FOR x:=0 TO width-1 DO
  S.GET(data+LONG(stride)*y+4L*x,pixel); IF pixel#before[y*width+x] THEN INC(ink) END
 END END;
 ASSERT(ink>0); ctrl.MarkCaret(root,FALSE);
 ctrl.SetSelection(1,8); ctrl.MarkSelection(root,TRUE); C.SurfaceFlush(surface);
 ink:=0;
 FOR y:=0 TO height-1 DO FOR x:=0 TO width-1 DO
  S.GET(data+LONG(stride)*y+4L*x,pixel); IF pixel#before[y*width+x] THEN INC(ink) END
 END END;
 ASSERT(ink>0); path:="NativeTextSelection.png"; ASSERT(C.WritePNG(surface,S.ADR(path))=0);
 ctrl.MarkSelection(root,FALSE); C.SurfaceFlush(surface);
 FOR y:=0 TO height-1 DO FOR x:=0 TO width-1 DO
  S.GET(data+LONG(stride)*y+4L*x,pixel); ASSERT(pixel=before[y*width+x])
 END END;
 ctrl.SetSelection(1,1); ctrl.SetCaret(3); oldLen:=t.Length();
 edit.op:=Controllers.pasteChar; edit.char:="Z"; edit.modifiers:={}; focus:=NIL;
 ctrl.HandleCtrlMsg(root,edit,focus);
 ASSERT(t.Length()=oldLen+1);
 reader:=t.NewReader(NIL); reader.SetPos(3); reader.ReadChar(ch); ASSERT(ch="Z");
 P.Detach(port); C.Destroy(cr); C.SurfaceDestroy(surface);
 DevCompilerLog.String("Original TextView shaped hits, caret, reversible selection and controller edit passed"); DevCompilerLog.Ln
END Run;
END NativeTextRender.
