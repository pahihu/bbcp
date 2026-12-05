MODULE DarwinHostPorts;
(* Offscreen screen port, 72 DPI. The caller owns the Cairo context.
   Detach before destroying it. All riders share the port, not clip state. *)
IMPORT S:=SYSTEM, Ports, Fonts, C:=DarwinCairoNative, D:=DarwinHostDrawing, F:=DarwinHostFonts;
TYPE
 Port* = POINTER TO RECORD (Ports.Port)
  cr,snapshot: S.ADDRESS; w,h: INTEGER; buffering: BOOLEAN; sl,st,sr,sb: INTEGER
 END;
 Rider = POINTER TO RECORD (Ports.Rider)
  p: Port; l,t,r,b: INTEGER
 END;
 Wide = POINTER TO ARRAY OF CHAR;

PROCEDURE (p: Port) GetSize*(OUT w,h: INTEGER);
BEGIN w:=p.w; h:=p.h END GetSize;
PROCEDURE (p: Port) SetSize*(w,h: INTEGER);
BEGIN ASSERT((w>=0)&(h>=0)); p.w:=w; p.h:=h END SetSize;

PROCEDURE (rd: Rider) SetRect(l,t,r,b: INTEGER);
BEGIN ASSERT((l<=r)&(t<=b)); rd.l:=l; rd.t:=t; rd.r:=r; rd.b:=b END SetRect;
PROCEDURE (rd: Rider) GetRect(OUT l,t,r,b: INTEGER);
BEGIN l:=rd.l; t:=rd.t; r:=rd.r; b:=rd.b END GetRect;
PROCEDURE (rd: Rider) Base(): Ports.Port;
BEGIN RETURN rd.p END Base;
PROCEDURE (rd: Rider) Move(dx,dy: INTEGER);
BEGIN INC(rd.l,dx); INC(rd.r,dx); INC(rd.t,dy); INC(rd.b,dy) END Move;
PROCEDURE Begin(rd: Rider): S.ADDRESS;
 VAR cr: S.ADDRESS;
BEGIN
 cr:=rd.p.cr; ASSERT(cr#0); C.Save(cr);
 C.Rectangle(cr,rd.l,rd.t,rd.r-rd.l,rd.b-rd.t); C.Clip(cr);
 RETURN cr
END Begin;
PROCEDURE End(cr: S.ADDRESS);
BEGIN C.Restore(cr); ASSERT(C.Status(cr)=0) END End;
PROCEDURE (rd: Rider) DrawRect(l,t,r,b,s: INTEGER; col: Ports.Color);
 VAR cr: S.ADDRESS; sw: REAL;
BEGIN
 ASSERT((l<=r)&(t<=b)&(s>=Ports.fill));
 cr:=Begin(rd); D.Color(cr,col);
 IF s=Ports.fill THEN C.Rectangle(cr,l,t,r-l,b-t); C.Fill(cr)
 ELSE
  sw:=MAX(1,s);
  IF (r-l<=sw*2) OR (b-t<=sw*2) THEN C.Rectangle(cr,l,t,r-l,b-t); C.Fill(cr)
  ELSE C.Rectangle(cr,l+sw/2,t+sw/2,r-l-sw,b-t-sw); C.LineWidth(cr,sw); C.Stroke(cr)
  END
 END;
 End(cr)
END DrawRect;
PROCEDURE (rd: Rider) DrawLine(x0,y0,x1,y1,s: INTEGER; col: Ports.Color);
 VAR cr: S.ADDRESS;
BEGIN
 cr:=Begin(rd); D.Color(cr,col); C.LineWidth(cr,MAX(1,s));
 C.MoveTo(cr,x0+0.5,y0+0.5); C.LineTo(cr,x1+0.5,y1+0.5); C.Stroke(cr); End(cr)
END DrawLine;
PROCEDURE (rd: Rider) DrawPath(IN p: ARRAY OF Ports.Point; n,s: INTEGER; col: Ports.Color; path: INTEGER);
 VAR cr: S.ADDRESS; i,j: INTEGER;
BEGIN
 ASSERT((n>=0)&(n<=LEN(p))); ASSERT((path>=Ports.openPoly)&(path<=Ports.closedBezier));
 ASSERT(s>=Ports.fill); ASSERT((s#Ports.fill) OR (path=Ports.closedPoly) OR (path=Ports.closedBezier));
 IF path=Ports.openBezier THEN ASSERT((n>=4)&(n MOD 3=1))
 ELSIF path=Ports.closedBezier THEN ASSERT((n>=3)&(n MOD 3=0))
 ELSE ASSERT(n>=2)
 END;
 cr:=Begin(rd); D.Color(cr,col); C.MoveTo(cr,p[0].x,p[0].y);
 IF path<=Ports.closedPoly THEN
  FOR i:=1 TO n-1 DO C.LineTo(cr,p[i].x,p[i].y) END
 ELSE
  i:=0;
  WHILE i+2<n DO
   j:=i+3; IF j=n THEN j:=0 END;
   C.CurveTo(cr,p[i+1].x,p[i+1].y,p[i+2].x,p[i+2].y,p[j].x,p[j].y);
   INC(i,3)
  END
 END;
 IF (path=Ports.closedPoly) OR (path=Ports.closedBezier) THEN C.ClosePath(cr) END;
 IF s=Ports.fill THEN C.Fill(cr) ELSE C.LineWidth(cr,MAX(1,s)); C.Stroke(cr) END;
 End(cr)
END DrawPath;
PROCEDURE Ellipse(cr: S.ADDRESS; x,y,rx,ry: REAL);
BEGIN
 C.Save(cr); C.Translate(cr,x,y); C.Scale(cr,rx,ry);
 C.Arc(cr,0.0,0.0,1.0,0.0,6.283185307179586); C.ClosePath(cr); C.Restore(cr)
END Ellipse;
PROCEDURE (rd: Rider) DrawOval(l,t,r,b,s: INTEGER; col: Ports.Color);
 VAR cr: S.ADDRESS; rx,ry,sw: REAL;
BEGIN
 ASSERT((l<=r)&(t<=b)&(s>=Ports.fill));
 IF (l<r)&(t<b) THEN
  cr:=Begin(rd); D.Color(cr,col); rx:=(r-l)/2; ry:=(b-t)/2;
  sw:=MAX(1,s);
  IF (s=Ports.fill) OR (rx<=sw/2) OR (ry<=sw/2) THEN
   Ellipse(cr,l+rx,t+ry,rx,ry); C.Fill(cr)
  ELSE
   Ellipse(cr,l+rx,t+ry,rx-sw/2,ry-sw/2); C.LineWidth(cr,sw); C.Stroke(cr)
  END;
  End(cr)
 END
END DrawOval;
(* Snapshot to an independent raster before any overlapping copy.
   The attached context uses identity pixel coordinates at 72 DPI. *)
PROCEDURE Capture(p: Port; l,t,r,b: INTEGER): S.ADDRESS;
 VAR image,cr: S.ADDRESS;
BEGIN
 image:=C.ImageSurface(C.argb32,r-l,b-t);
 IF C.SurfaceStatus(image)#0 THEN C.SurfaceDestroy(image); RETURN 0 END;
 cr:=C.Create(image); C.Operator(cr,C.source);
 C.SourceSurface(cr,C.GetTarget(p.cr),-l,-t); C.Paint(cr);
 IF C.Status(cr)#0 THEN C.Destroy(cr); C.SurfaceDestroy(image); RETURN 0 END;
 C.Destroy(cr); RETURN image
END Capture;
PROCEDURE (rd: Rider) SaveRect(l,t,r,b: INTEGER; VAR res: INTEGER);
 VAR p: Port;
BEGIN
 p:=rd.p; ASSERT((l<=r)&(t<=b)&(p.cr#0)&~p.buffering&(p.snapshot=0));
 res:=1;
 l:=MAX(0,l); t:=MAX(0,t); r:=MIN(p.w,r); b:=MIN(p.h,b);
 IF (l<r)&(t<b) THEN
  p.snapshot:=Capture(p,l,t,r,b);
  IF p.snapshot#0 THEN p.sl:=l; p.st:=t; p.sr:=r; p.sb:=b; res:=0 END
 END
END SaveRect;
PROCEDURE (rd: Rider) RestoreRect(l,t,r,b: INTEGER; dispose: BOOLEAN);
 VAR p: Port; cr: S.ADDRESS;
BEGIN
 p:=rd.p; ASSERT((l<=r)&(t<=b)&(p.snapshot#0)&~p.buffering);
 l:=MAX(l,p.sl); t:=MAX(t,p.st); r:=MIN(r,p.sr); b:=MIN(b,p.sb);
 IF (l<r)&(t<b) THEN
  cr:=Begin(rd); C.Operator(cr,C.source); C.SourceSurface(cr,p.snapshot,p.sl,p.st);
  C.Rectangle(cr,l,t,r-l,b-t); C.Fill(cr); End(cr)
 END;
 IF dispose THEN C.SurfaceDestroy(p.snapshot); p.snapshot:=0 END
END RestoreRect;
PROCEDURE (rd: Rider) MarkRect(l,t,r,b,s,mode: INTEGER; show: BOOLEAN);
 VAR cr: S.ADDRESS; x,y,step,sw,ol,ot,orr,ob: INTEGER;
BEGIN
 ASSERT((mode>=Ports.invert)&(mode<=Ports.dim75)); ASSERT(s>=Ports.fill);
 ol:=l; ot:=t; orr:=r; ob:=b;
 l:=MAX(0,MAX(l,rd.l)); t:=MAX(0,MAX(t,rd.t));
 r:=MIN(rd.p.w,MIN(r,rd.r)); b:=MIN(rd.p.h,MIN(b,rd.b));
 IF (l<r)&(t<b) THEN
  cr:=Begin(rd);
  (* Difference with opaque white is its own inverse on the opaque
     screen image. The original framework pairs show/hide calls. *)
  C.Operator(cr,C.difference); C.Antialias(cr,C.antialiasNone); C.SourceRGB(cr,1.0,1.0,1.0);
  IF s#Ports.fill THEN
   sw:=MAX(1,s);
   C.Rectangle(cr,ol,ot,orr-ol,ob-ot);
   IF (orr-ol>2*sw)&(ob-ot>2*sw) THEN
    C.MoveTo(cr,ol+sw,ot+sw); C.LineTo(cr,ol+sw,ob-sw);
    C.LineTo(cr,orr-sw,ob-sw); C.LineTo(cr,orr-sw,ot+sw); C.ClosePath(cr)
   END;
   C.Clip(cr)
  END;
  IF mode<=Ports.hilite THEN C.Rectangle(cr,l,t,r-l,b-t); C.Fill(cr)
  ELSE
   FOR y:=t TO b-1 DO
    FOR x:=l TO r-1 DO
     step:=(x MOD 2)+2*(y MOD 2);
     IF step<mode-1 THEN C.Rectangle(cr,x,y,1,1) END
    END;
    C.Fill(cr)
   END
  END;
  End(cr)
 END
END MarkRect;
PROCEDURE (rd: Rider) Scroll(dx,dy: INTEGER);
 VAR l,t,r,b,x,y,u,v: INTEGER; image,cr: S.ADDRESS;
BEGIN
 l:=MAX(0,rd.l); t:=MAX(0,rd.t); r:=MIN(rd.p.w,rd.r); b:=MIN(rd.p.h,rd.b);
 IF (l<r)&(t<b)&(dx>l-r)&(dx<r-l)&(dy>t-b)&(dy<b-t)&((dx#0) OR (dy#0)) THEN
  x:=MAX(l,l-dx); y:=MAX(t,t-dy); u:=MIN(r,r-dx); v:=MIN(b,b-dy);
  image:=Capture(rd.p,x,y,u,v); ASSERT(image#0);
  cr:=Begin(rd); C.Operator(cr,C.source); C.SourceSurface(cr,image,x+dx,y+dy);
  C.Rectangle(cr,x+dx,y+dy,u-x,v-y); C.Fill(cr); End(cr); C.SurfaceDestroy(image)
 END
END Scroll;
PROCEDURE (rd: Rider) SetCursor(cursor: INTEGER);
BEGIN ASSERT(FALSE,99) END SetCursor;
PROCEDURE (rd: Rider) Input(OUT x,y: INTEGER; OUT modifiers: SET; OUT isDown: BOOLEAN);
BEGIN ASSERT(FALSE,99) END Input;
PROCEDURE (rd: Rider) DrawString(x,y: INTEGER; col: Ports.Color; IN s: ARRAY OF CHAR; font: Fonts.Font);
 VAR cr: S.ADDRESS;
BEGIN
 cr:=Begin(rd); D.DrawString(cr,x*Ports.point,y*Ports.point,col,s,font); End(cr)
END DrawString;
PROCEDURE (rd: Rider) DrawSpace(x,y,w: INTEGER; col: Ports.Color; font: Fonts.Font);
 VAR asc,dsc,fw: INTEGER;
BEGIN
 font.GetBounds(asc,dsc,fw);
 IF Fonts.underline IN font.style THEN rd.DrawLine(x,y+1,x+w,y+1,0,col) END;
 IF Fonts.strikeout IN font.style THEN rd.DrawLine(x,y-asc DIV (3*Ports.point),x+w,y-asc DIV (3*Ports.point),0,col) END
END DrawSpace;
PROCEDURE Widen(IN s: ARRAY OF SHORTCHAR): Wide;
 VAR a: Wide; i,n: INTEGER;
BEGIN
 n:=LEN(s$); NEW(a,n+1); FOR i:=0 TO n-1 DO a[i]:=s[i] END; a[n]:=0X; RETURN a
END Widen;
PROCEDURE (rd: Rider) DrawSString(x,y: INTEGER; col: Ports.Color; IN s: ARRAY OF SHORTCHAR; font: Fonts.Font);
 VAR a: Wide;
BEGIN a:=Widen(s); rd.DrawString(x,y,col,a^,font) END DrawSString;
(* Use the full shaped layout, never independently measured prefixes. *)
PROCEDURE (rd: Rider) CharIndex(x,pos: INTEGER; IN s: ARRAY OF CHAR; font: Fonts.Font): INTEGER;
BEGIN RETURN F.HitPoint(font,s,pos-x) END CharIndex;
PROCEDURE (rd: Rider) CharPos(x,index: INTEGER; IN s: ARRAY OF CHAR; font: Fonts.Font): INTEGER;
BEGIN RETURN x+F.CursorPoint(font,s,index) END CharPos;
PROCEDURE (rd: Rider) SCharIndex(x,pos: INTEGER; IN s: ARRAY OF SHORTCHAR; font: Fonts.Font): INTEGER;
 VAR a: Wide;
BEGIN a:=Widen(s); RETURN rd.CharIndex(x,pos,a^,font) END SCharIndex;
PROCEDURE (rd: Rider) SCharPos(x,index: INTEGER; IN s: ARRAY OF SHORTCHAR; font: Fonts.Font): INTEGER;
 VAR a: Wide;
BEGIN a:=Widen(s); RETURN rd.CharPos(x,index,a^,font) END SCharPos;
PROCEDURE (p: Port) NewRider*(): Ports.Rider;
 VAR rd: Rider;
BEGIN NEW(rd); rd.p:=p; rd.SetRect(0,0,p.w,p.h); RETURN rd END NewRider;
PROCEDURE (p: Port) OpenBuffer*(l,t,r,b: INTEGER);
BEGIN ASSERT((p.cr#0)&~p.buffering); p.buffering:=TRUE END OpenBuffer;
PROCEDURE (p: Port) CloseBuffer*;
BEGIN ASSERT(p.buffering); p.buffering:=FALSE END CloseBuffer;
PROCEDURE Attach*(cr: S.ADDRESS; w,h: INTEGER): Port;
 VAR p: Port;
BEGIN
 ASSERT((cr#0)&(w>0)&(h>0)); NEW(p); p.Init(Ports.point,Ports.screen);
 p.cr:=cr; p.SetSize(w,h); RETURN p
END Attach;
PROCEDURE Rebind*(p: Port; cr: S.ADDRESS; w,h: INTEGER);
(* Replace the borrowed raster without invalidating existing riders. *)
BEGIN
 ASSERT((p.cr#0)&(cr#0)&(w>0)&(h>0)&~p.buffering&(p.snapshot=0));
 p.cr:=cr; p.SetSize(w,h)
END Rebind;
PROCEDURE Detach*(p: Port);
BEGIN ASSERT(~p.buffering); IF p.snapshot#0 THEN C.SurfaceDestroy(p.snapshot); p.snapshot:=0 END; p.cr:=0 END Detach;
END DarwinHostPorts.
