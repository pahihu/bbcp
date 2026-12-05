MODULE DarwinGtkDocument;
(* First real GTK2 document window. GTK objects and Cairo surfaces are
   explicitly owned; the window is destroyed before the command returns.
   The original model, document, view and frame are CP heap roots. *)
IMPORT S:=SYSTEM, G:=DarwinGtk2Native, W:=DarwinGtkDocumentNative,
 B:=DarwinGtkBridge, O:=DarwinGObjectNative, K:=DarwinGdk2Native, L:=DarwinGLibNative,
 C:=DarwinCairoNative, P:=DarwinHostPorts, DarwinHostFonts, DarwinHostCall, Q:=DarwinHostSequencer, Ports, Views,
 TextModels, TextViews, TextControllers, Controllers, Documents, Sequencers, Kernel, Log:=DevCompilerLog;
VAR window,area,surface,cr: S.ADDRESS; running: BOOLEAN;
 port: P.Port; root: Views.RootFrame; model: TextModels.Model;
 view: TextViews.View; doc: Documents.Document; ctrl: TextControllers.Controller;
 width,height,frames: INTEGER; seq: Sequencers.Sequencer;

PROCEDURE ReleaseRaster;
BEGIN
 IF port#NIL THEN P.Detach(port); port:=NIL END;
 IF cr#0 THEN C.Destroy(cr); cr:=0 END;
 IF surface#0 THEN C.SurfaceDestroy(surface); surface:=0 END
END ReleaseRaster;

PROCEDURE Render(w,h: INTEGER);
 VAR nextSurface,nextCr: S.ADDRESS;
BEGIN
 IF (w#width) OR (h#height) OR (surface=0) THEN
  (* The root, view and model survive resizing; existing riders refer to
     the same port. AdaptRoot recomputes clipping against the new extent. *)
  nextSurface:=C.ImageSurface(C.argb32,w,h); ASSERT(C.SurfaceStatus(nextSurface)=0);
  nextCr:=C.Create(nextSurface); ASSERT(C.Status(nextCr)=0);
  IF port=NIL THEN
   port:=P.Attach(nextCr,w,h); NEW(root); root.ConnectTo(port);
   Views.SetRoot(root,view,TRUE,{}); seq:=Q.Attach(doc.Domain(),root); ctrl.SetCaret(model.Length())
  ELSE
   P.Rebind(port,nextCr,w,h); C.Destroy(cr); C.SurfaceDestroy(surface)
  END;
  surface:=nextSurface; cr:=nextCr; width:=w; height:=h;
  Views.AdaptRoot(root)
 END;
 Views.ValidateRoot(root); C.SourceRGB(cr,1.0,1.0,1.0); C.Paint(cr);
 Views.RestoreRoot(root,0,0,w*Ports.point,h*Ports.point)
END Render;

PROCEDURE [ccall] Exposed(widget,event,data: S.ADDRESS);
 VAR alloc: RECORD x,y,w,h: INTEGER END; drawable,target: S.ADDRESS;
BEGIN
 ASSERT(widget=area);
 W.GetAllocation(widget,S.ADR(alloc));
 IF (alloc.w>0)&(alloc.h>0) THEN
  drawable:=W.GetWindow(widget); ASSERT(drawable#0);
  Render(alloc.w,alloc.h);
  target:=K.CairoCreate(drawable); ASSERT((target#0)&(C.Status(target)=0));
  C.SourceSurface(target,surface,0.0,0.0); C.Paint(target);
  ASSERT(C.Status(target)=0); C.Destroy(target);
  INC(frames)
 END
END Exposed;

(* Translate GTK keysyms to the original BlackBox control characters.
   The controller owns caret movement, selection and model mutations. *)
PROCEDURE HandleKey(key,state: INTEGER): BOOLEAN;
 VAR mods: SET; msg: Controllers.EditMsg; code: INTEGER; nav: BOOLEAN;
BEGIN
 IF (root=NIL) OR (ctrl=NIL) THEN RETURN FALSE END;
 mods:=S.VAL(SET,state); IF mods*{3,26,27,28}#{} THEN RETURN FALSE END;
 IF (2 IN mods)&((key=ORD("z")) OR (key=ORD("Z")) OR (key=ORD("y")) OR (key=ORD("Y"))) THEN
  IF (key=ORD("y")) OR (key=ORD("Y")) OR (0 IN mods) THEN
   IF seq.CanRedo() THEN seq.Redo END
  ELSE IF seq.CanUndo() THEN seq.Undo END
  END;
  W.QueueDraw(area); RETURN TRUE
 END;
 msg.modifiers:={}; nav:=FALSE;
 CASE key OF
 | 0FF08H: msg.char:=8X (* Backspace *)
 | 0FFFFH,0FF9FH: msg.char:=7X (* Delete *)
 | 0FF0DH,0FF8DH: msg.char:=3X (* Return *)
 | 0FF09H: msg.char:=TextModels.tab
 | 0FF51H,0FF96H: msg.char:=1CX; nav:=TRUE
 | 0FF53H,0FF98H: msg.char:=1DX; nav:=TRUE
 | 0FF52H,0FF97H: msg.char:=1EX; nav:=TRUE
 | 0FF54H,0FF99H: msg.char:=1FX; nav:=TRUE
 | 0FF50H,0FF95H: msg.char:=10X; nav:=TRUE
 | 0FF57H,0FF9CH: msg.char:=11X; nav:=TRUE
 ELSE
  code:=K.KeyvalToUnicode(key);
  (* CP CHAR is one UTF-16 unit. Do not split supplementary scalars
     into two independent edits before scalar-safe cursor/delete support. *)
  IF (code<32) OR ((code>=127)&(code<160)) OR (code>0FFFFH) OR
     ((code>=0D800H)&(code<=0DFFFH)) THEN RETURN FALSE END;
  msg.char:=CHR(code)
 END;
 IF (2 IN mods)&~nav THEN RETURN FALSE END;
 IF 0 IN mods THEN INCL(msg.modifiers,Controllers.extend) END;
 IF 2 IN mods THEN INCL(msg.modifiers,Controllers.modify) END;
 msg.op:=Controllers.pasteChar;
 Views.ForwardCtrlMsg(root,msg);
 W.QueueDraw(area); RETURN TRUE
END HandleKey;

PROCEDURE [ccall] KeyPressed(widget,event,handled: S.ADDRESS);
 VAR key,state,value: INTEGER;
BEGIN
 ASSERT(widget=area); value:=0;
 IF B.KeyData(event,key,state)#0 THEN IF HandleKey(key,state) THEN value:=1 END END;
 S.PUT(handled,value)
END KeyPressed;

PROCEDURE [ccall] Closed(widget,data: S.ADDRESS);
BEGIN
 ASSERT(widget=window); window:=0; area:=0;
 IF running THEN G.MainQuit END
END Closed;

PROCEDURE Open(): BOOLEAN;
 VAR title,signal: ARRAY 64 OF SHORTCHAR; id: LONGINT;
BEGIN
 ASSERT((window=0)&(area=0)&(surface=0));
 IF G.InitCheck(0,0)=0 THEN
  Log.String("GTK2 display initialization failed"); Log.Ln; RETURN FALSE
 END;
 frames:=0; width:=0; height:=0;
 model:=TextModels.dir.NewFromString("Original BlackBox TextView in a native ARM64 GTK2 window");
 view:=TextViews.dir.New(model); ASSERT(view.ThisController() IS TextControllers.Controller);
 ctrl:=view.ThisController()(TextControllers.Controller);
 doc:=Documents.dir.New(view,600*Ports.point,300*Ports.point);
 window:=G.WindowNew(0); ASSERT(window#0);
 area:=W.DrawingAreaNew(); ASSERT(area#0);
 title:="BBCP ARM64 - native document"; signal:="destroy";
 G.SetTitle(window,S.ADR(title)); G.SetDefaultSize(window,600,300); G.Add(window,area);
 id:=O.Connect(window,S.ADR(signal),S.ADR(Closed),0,0,0); ASSERT(id#0);
 id:=B.ConnectExpose(area,S.ADR(Exposed)); ASSERT(id#0);
 W.SetCanFocus(area,1); W.AddEvents(area,1024);
 id:=B.ConnectKey(area,S.ADR(KeyPressed)); ASSERT(id#0);
 G.ShowAll(window); W.GrabFocus(area); RETURN TRUE
END Open;

PROCEDURE Finish;
BEGIN
 IF window#0 THEN G.Destroy(window) END;
 ASSERT((window=0)&(area=0));
 IF seq#NIL THEN Q.Detach(seq); seq:=NIL END;
 IF root#NIL THEN root.ConnectTo(NIL); root:=NIL END;
 ReleaseRaster; ctrl:=NIL; doc:=NIL; view:=NIL; model:=NIL
END Finish;

PROCEDURE Run*;
BEGIN
 IF ~Open() THEN Kernel.Quit(1); RETURN END;
 IF window#0 THEN running:=TRUE; G.Main; running:=FALSE END;
 Finish; Log.String("Native GTK2 document window closed"); Log.Ln
END Run;

PROCEDURE CheckKeys;
 VAR n,beg,end: INTEGER; reader: TextModels.Reader; ch: CHAR;
BEGIN
 n:=model.Length(); ctrl.SetCaret(0);
 ASSERT(HandleKey(ORD("X"),0)); ASSERT((model.Length()=n+1)&(ctrl.CaretPos()=1));
 ASSERT(HandleKey(1000151H,0)); ASSERT((model.Length()=n+2)&(ctrl.CaretPos()=2));
 reader:=model.NewReader(NIL); reader.SetPos(0); reader.ReadChar(ch); ASSERT(ch="X");
 reader.ReadChar(ch); ASSERT(ch=0151X);
 ASSERT(HandleKey(0FF51H,1)); ctrl.GetSelection(beg,end); ASSERT((beg=1)&(end=2));
 ASSERT(HandleKey(ORD("Y"),0)); ASSERT(model.Length()=n+2);
 reader.SetPos(1); reader.ReadChar(ch); ASSERT(ch="Y");
 ASSERT(HandleKey(0FF08H,0)); ASSERT(model.Length()=n+1);
 ASSERT(HandleKey(0FF50H,0)); ASSERT(ctrl.CaretPos()=0);
 ASSERT(HandleKey(0FFFFH,0)); ASSERT(model.Length()=n);
 reader.SetPos(0); reader.ReadChar(ch); ASSERT(ch="O");
 ASSERT(HandleKey(0FF0DH,0)); ASSERT(model.Length()=n+1);
 reader.SetPos(0); reader.ReadChar(ch); ASSERT(ch=TextModels.line);
 ASSERT(HandleKey(0FF08H,0)); ASSERT(model.Length()=n);
 ASSERT(~HandleKey(ORD("A"),4)); ASSERT(~HandleKey(101F600H,0));
 ASSERT(model.Length()=n);
 seq.StopBunching; ctrl.SetCaret(0);
 ASSERT(HandleKey(ORD("Z"),0)); ASSERT(model.Length()=n+1);
 ASSERT(HandleKey(ORD("z"),4)); ASSERT(model.Length()=n);
 ASSERT(HandleKey(ORD("y"),4)); ASSERT(model.Length()=n+1);
 ASSERT(HandleKey(ORD("z"),4)); ASSERT(model.Length()=n);
 Log.String("Native GTK2 controller keyboard editing and undo/redo passed"); Log.Ln
END CheckKeys;

PROCEDURE Smoke*;
 VAR result,old,w,h,x,y,stride,pixel,ink,i: INTEGER; pixels: S.ADDRESS;
BEGIN
 IF ~Open() THEN Kernel.Quit(1); RETURN END;
 i:=0;
 WHILE (frames=0)&(window#0)&(i<5000) DO result:=W.Iteration(0); L.Sleep(1000); INC(i) END;
 ASSERT((frames>0)&(window#0));
 w:=width; h:=height;
 C.SurfaceFlush(surface); pixels:=C.ImageData(surface); stride:=C.ImageStride(surface); ink:=0;
 FOR y:=0 TO h-1 DO FOR x:=0 TO w-1 DO
  S.GET(pixels+LONG(stride)*y+4L*x,pixel); IF pixel=0FF000000H THEN INC(ink) END
 END END;
 ASSERT(ink>20); CheckKeys;
 old:=frames; W.Resize(window,w+40,h+30); W.QueueDraw(area); i:=0;
 WHILE ((frames=old) OR ((width=w)&(height=h)))&(window#0)&(i<5000) DO
  result:=W.Iteration(0); L.Sleep(1000); INC(i)
 END;
 ASSERT((frames>old)&((width#w) OR (height#h)));
 Finish;
 Log.String("Native GTK2 document expose, raster, resize and destroy passed"); Log.Ln
END Smoke;
END DarwinGtkDocument.
