MODULE NativeLinPortsHeadless;
IMPORT SYSTEM, Kernel, Fonts, Ports, LinPorts, LinFonts, Gdk:=LinGtk2Gdk,
 Log:=DevCompilerLog;
TYPE PAP = POINTER TO Gdk.GdkPoints;
PROCEDURE RegionFromPoints(IN pts: ARRAY OF Ports.Point);
 VAR pap: PAP; region: Gdk.GdkRegion; rect: Gdk.GdkRectangle;
BEGIN
 pap:=SYSTEM.VAL(PAP,SYSTEM.ADR(pts));
 region:=Gdk.gdk_region_polygon(pap,LEN(pts),0);
 ASSERT(region#NIL);
 Gdk.gdk_region_get_clipbox(region,SYSTEM.ADR(rect));
 ASSERT((rect.x=2)&(rect.y=3)&(rect.width=13)&(rect.height=17));
 Gdk.gdk_region_destroy(region)
END RegionFromPoints;
PROCEDURE Run*;
 VAR p: LinPorts.Port; rd: LinPorts.Rider; f: Fonts.Font;
 pt: Ports.Point; gp: Gdk.GdkPoint;
 pts: ARRAY 4 OF Ports.Point; dynamic: POINTER TO ARRAY OF Ports.Point;
 l,t,r,b,w,h,x,i: INTEGER;
BEGIN
 ASSERT(SIZE(Ports.Point)=8); ASSERT(SIZE(Gdk.GdkPoint)=8);
 ASSERT(SYSTEM.ADR(pt.x)-SYSTEM.ADR(pt)=SYSTEM.ADR(gp.x)-SYSTEM.ADR(gp));
 ASSERT(SYSTEM.ADR(pt.y)-SYSTEM.ADR(pt)=SYSTEM.ADR(gp.y)-SYSTEM.ADR(gp));
 pts[0].x:=2; pts[0].y:=3; pts[1].x:=15; pts[1].y:=3;
 pts[2].x:=15; pts[2].y:=20; pts[3].x:=2; pts[3].y:=20;
 RegionFromPoints(pts);
 NEW(dynamic,4);
 FOR i:=0 TO 3 DO dynamic[i]:=pts[i] END;
 RegionFromPoints(dynamic^);
 NEW(p); p.Init(LinFonts.pixel,FALSE); p.SetSize(160,120);
 p.GetSize(w,h); ASSERT((w=160)&(h=120));
 rd:=p.NewRider(); ASSERT(rd.Base()=p);
 rd.SetRect(10,20,100,80); rd.GetRect(l,t,r,b);
 ASSERT((l=10)&(t=20)&(r=100)&(b=80));
 rd.Move(3,-5); rd.GetRect(l,t,r,b);
 ASSERT((l=10)&(t=20)&(r=100)&(b=80));
 f:=Fonts.dir.Default(); ASSERT(f#NIL);
 FOR i:=1 TO 3 DO
  x:=rd.CharPos(4,i,"abcd",f); ASSERT(x>4);
  ASSERT(rd.CharIndex(4,x,"abcd",f)=i);
  ASSERT(rd.SCharPos(4,i,"abcd",f)=x);
  ASSERT(rd.SCharIndex(4,x,"abcd",f)=i)
 END;
 x:=rd.CharPos(4,2,"árvíz",f); ASSERT(x>4);
 ASSERT(rd.CharIndex(4,x,"árvíz",f)=2);
 Kernel.Collect;
 ASSERT(rd.Base()=p);
 Log.String("Original LinPorts headless: point layout, port/rider state, ASCII and Unicode Pango positions OK"); Log.Ln
END Run;
END NativeLinPortsHeadless.
