MODULE NativeLinRastersPng;
IMPORT SYSTEM, Files, Stores, Kernel, Ports, StdRasters, LinRastersPng,
 P:=LinPrintPorts, C:=LinCairo, LinPorts, Gdk:=LinGtk2Gdk, O:=LinGtk2GObject, Log:=DevCompilerLog;
PROCEDURE Fixture(): Files.File;
VAR b: POINTER TO ARRAY OF BYTE; f: Files.File; w: Files.Writer;
BEGIN
    NEW(b,93);
    b[0]:=-119; b[1]:=80; b[2]:=78; b[3]:=71; b[4]:=13; b[5]:=10; b[6]:=26; b[7]:=10;
    b[8]:=0; b[9]:=0; b[10]:=0; b[11]:=13; b[12]:=73; b[13]:=72; b[14]:=68; b[15]:=82;
    b[16]:=0; b[17]:=0; b[18]:=0; b[19]:=2; b[20]:=0; b[21]:=0; b[22]:=0; b[23]:=1;
    b[24]:=8; b[25]:=6; b[26]:=0; b[27]:=0; b[28]:=0; b[29]:=-12; b[30]:=34; b[31]:=127;
    b[32]:=-118; b[33]:=0; b[34]:=0; b[35]:=0; b[36]:=9; b[37]:=112; b[38]:=72; b[39]:=89;
    b[40]:=115; b[41]:=0; b[42]:=0; b[43]:=14; b[44]:=-60; b[45]:=0; b[46]:=0; b[47]:=14;
    b[48]:=-60; b[49]:=1; b[50]:=-107; b[51]:=43; b[52]:=14; b[53]:=27; b[54]:=0; b[55]:=0;
    b[56]:=0; b[57]:=15; b[58]:=73; b[59]:=68; b[60]:=65; b[61]:=84; b[62]:=120; b[63]:=-100;
    b[64]:=99; b[65]:=-8; b[66]:=-49; b[67]:=-64; b[68]:=-16; b[69]:=31; b[70]:=8; b[71]:=27;
    b[72]:=0; b[73]:=16; b[74]:=121; b[75]:=3; b[76]:=126; b[77]:=125; b[78]:=99; b[79]:=-50;
    b[80]:=-41; b[81]:=0; b[82]:=0; b[83]:=0; b[84]:=0; b[85]:=73; b[86]:=69; b[87]:=78;
    b[88]:=68; b[89]:=-82; b[90]:=66; b[91]:=96; b[92]:=-126;

    f:=Files.dir.Temp(); w:=f.NewWriter(NIL); w.WriteBytes(b,0,LEN(b)); RETURN f
END Fixture;
PROCEDURE Pixel(s: C.cairo_surface_t; x,y: INTEGER): INTEGER;
VAR v: INTEGER;
BEGIN
 C.cairo_surface_flush(s);
 SYSTEM.GET(C.cairo_image_surface_get_data(s)+y*C.cairo_image_surface_get_stride(s)+x*4,v);
 RETURN v
END Pixel;
PROCEDURE Run*;
VAR f, store: Files.File; r: StdRasters.Raster; m: StdRasters.Model;
 sw: Stores.Writer; sr: Stores.Reader; st: Stores.Store; w,h: INTEGER;
 p: P.Port; rd: P.Rider; s: C.cairo_surface_t;
BEGIN
 LinRastersPng.Install;
 ASSERT(StdRasters.CanHandle("PNG")); ASSERT(StdRasters.CanHandle("png"));
 ASSERT(~StdRasters.CanHandle("jpg"));
 f:=Fixture(); r:=StdRasters.New("png");
 StdRasters.InitFromFileRange(r,f.NewReader(NIL),0,f.Length(),StdRasters.deep);
 r.GetSize(w,h); ASSERT((w=2*Ports.inch DIV 96)&(h=Ports.inch DIV 96));
 m:=StdRasters.NewModel(r,"png");
 store:=Files.dir.Temp(); sw.ConnectTo(store); sw.WriteStore(m); sw.ConnectTo(NIL);
 sr.ConnectTo(store); sr.ReadStore(st); ASSERT(st IS StdRasters.Model);
 m:=st(StdRasters.Model); r:=m.raster; sr.ConnectTo(NIL);
 Kernel.Collect; r.GetSize(w,h); ASSERT((w=2*Ports.inch DIV 96)&(h=Ports.inch DIV 96));
 s:=C.cairo_image_surface_create(C.CAIRO_FORMAT_ARGB32,16,16);
 NEW(p); p.Init(Ports.inch DIV 96,TRUE); p.SetSize(16,16); p.cr:=C.cairo_create(s);
 rd:=p.NewRider(); rd.DrawRect(0,0,16,16,Ports.fill,Ports.white);
 r.Draw(rd,2,2);
 ASSERT(Pixel(s,2,2)=0FFFF0000H); ASSERT(Pixel(s,3,2)=0FF7FFF7FH);
 rd.SetRect(5,5,6,6); r.Draw(rd,5,5);
 ASSERT(Pixel(s,5,5)=0FFFF0000H); ASSERT(Pixel(s,6,5)=0FFFFFFFFH);
 C.cairo_destroy(p.cr); C.cairo_surface_destroy(s);
 r:=NIL; m:=NIL; st:=NIL; Kernel.Collect;
 Log.String("Original LinRastersPng: directory, DPI, deep copy, Stores round trip, print RGBA, clipping and GC OK"); Log.Ln
END Run;
PROCEDURE Screen*;
VAR f: Files.File; r: StdRasters.Raster; p: LinPorts.Port; rd: LinPorts.Rider;
 map: Gdk.GdkPixmap; cr: Gdk.t; pix: Gdk.GdkPixbuf; pixels: Gdk.RGBBytes;
 i,u: INTEGER;
BEGIN
 LinRastersPng.Install;
 f:=Fixture(); r:=StdRasters.New("png");
 StdRasters.InitFromFileRange(r,f.NewReader(NIL),0,f.Length(),StdRasters.shallow);
 map:=Gdk.gdk_pixmap_new(Gdk.gdk_get_default_root_window(),32,32,-1);
 ASSERT(map#NIL); NEW(p); p.Init(Ports.inch DIV 96,FALSE);
 p.SetSize(32,32); p.SetDrawable(map); rd:=p.NewRider();
 FOR i:=0 TO 6 DO
  u:=Ports.inch DIV (96*(i+1)); p.Init(u,FALSE);
  cr:=Gdk.gdk_cairo_create(map); C.cairo_set_source_rgb(SYSTEM.VAL(C.cairo_t,cr),1,1,1); Gdk.cairo_paint(cr); Gdk.cairo_destroy(cr);
  rd.SetRect(2,2,2,2); r.Draw(rd,2,2);
  Gdk.gdk_flush;
  pix:=Gdk.gdk_pixbuf_get_from_drawable(NIL,map,Gdk.gdk_colormap_get_system(),2,2,0,0,2,1);
  ASSERT(pix#NIL); pixels:=Gdk.gdk_pixbuf_get_pixels(pix);
  ASSERT(ORD(pixels[0])=255); ASSERT(ORD(pixels[1])=0); ASSERT(ORD(pixels[2])=0);
  ASSERT((ORD(pixels[3])=255)&(ORD(pixels[4])=255)&(ORD(pixels[5])=255));
  O.g_object_unref(pix)
 END;
 p.SetDrawable(NIL); O.g_object_unref(map); r:=NIL; Kernel.Collect;
 Log.String("Original LinRastersPng: screen pixmap, clipping and scaled-cache overflow OK"); Log.Ln
END Screen;
END NativeLinRastersPng.
