MODULE DarwinGtkDocument;
(* First real GTK2 document window. GTK objects and Cairo surfaces are
   explicitly owned; the window is destroyed before the command returns.
   The original model, document, view and frame are CP heap roots. *)
IMPORT S:=SYSTEM, G:=DarwinGtk2Native, W:=DarwinGtkDocumentNative,
 B:=DarwinGtkBridge, O:=DarwinGObjectNative, K:=DarwinGdk2Native, L:=DarwinGLibNative,
 C:=DarwinCairoNative, P:=DarwinHostPorts, DarwinHostFonts, DarwinHostCall, Ports, Views,
 TextModels, TextViews, Documents, Kernel, Log:=DevCompilerLog;
VAR window,area,surface,cr: S.ADDRESS; running: BOOLEAN;
 port: P.Port; root: Views.RootFrame; model: TextModels.Model;
 view: TextViews.View; doc: Documents.Document;
 width,height,frames: INTEGER;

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
   Views.SetRoot(root,view,FALSE,{})
  ELSE
   P.Rebind(port,nextCr,w,h); C.Destroy(cr); C.SurfaceDestroy(surface)
  END;
  surface:=nextSurface; cr:=nextCr; width:=w; height:=h;
  Views.AdaptRoot(root)
 END;
 C.SourceRGB(cr,1.0,1.0,1.0); C.Paint(cr);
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
 view:=TextViews.dir.New(model); ASSERT(view.ThisController()#NIL);
 doc:=Documents.dir.New(view,600*Ports.point,300*Ports.point);
 window:=G.WindowNew(0); ASSERT(window#0);
 area:=W.DrawingAreaNew(); ASSERT(area#0);
 title:="BBCP ARM64 - native document"; signal:="destroy";
 G.SetTitle(window,S.ADR(title)); G.SetDefaultSize(window,600,300); G.Add(window,area);
 id:=O.Connect(window,S.ADR(signal),S.ADR(Closed),0,0,0); ASSERT(id#0);
 id:=B.ConnectExpose(area,S.ADR(Exposed)); ASSERT(id#0);
 G.ShowAll(window); RETURN TRUE
END Open;

PROCEDURE Finish;
BEGIN
 IF window#0 THEN G.Destroy(window) END;
 ASSERT((window=0)&(area=0));
 IF root#NIL THEN root.ConnectTo(NIL); root:=NIL END;
 ReleaseRaster; doc:=NIL; view:=NIL; model:=NIL
END Finish;

PROCEDURE Run*;
BEGIN
 IF ~Open() THEN Kernel.Quit(1); RETURN END;
 IF window#0 THEN running:=TRUE; G.Main; running:=FALSE END;
 Finish; Log.String("Native GTK2 document window closed"); Log.Ln
END Run;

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
 ASSERT(ink>20);
 old:=frames; W.Resize(window,w+40,h+30); W.QueueDraw(area); i:=0;
 WHILE ((frames=old) OR ((width=w)&(height=h)))&(window#0)&(i<5000) DO
  result:=W.Iteration(0); L.Sleep(1000); INC(i)
 END;
 ASSERT((frames>old)&((width#w) OR (height#h)));
 Finish;
 Log.String("Native GTK2 document expose, raster, resize and destroy passed"); Log.Ln
END Smoke;
END DarwinGtkDocument.
