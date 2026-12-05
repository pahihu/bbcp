MODULE NativeLinPorts;
IMPORT SYSTEM, Kernel, Ports, Fonts, LinPorts, LinFonts, Gtk:=LinGtk2Gtk,
 Gdk:=LinGtk2Gdk, GObject:=LinGtk2GObject, Log:=DevCompilerLog;
PROCEDURE RawPixel(drawable: Gdk.GdkDrawable; x,y: INTEGER): INTEGER;
 VAR image: Gdk.GdkImage; result: INTEGER;
BEGIN
 Gdk.gdk_flush;
 image:=Gdk.gdk_drawable_get_image(drawable,x,y,1,1);
 IF image=NIL THEN RETURN -1 END;
 result:=Gdk.gdk_image_get_pixel(image,0,0);
 Gdk.gdk_image_unref(image);
 RETURN result
END RawPixel;

PROCEDURE RGBPixel(drawable: Gdk.GdkDrawable; x,y: INTEGER): INTEGER;
 VAR pixbuf: Gdk.GdkPixbuf; pixels: Gdk.RGBBytes; result: INTEGER; cm: Gdk.GdkColormap;
BEGIN
 Gdk.gdk_flush;
 cm:=Gdk.gdk_drawable_get_colormap(drawable);
 IF cm=NIL THEN cm:=Gdk.gdk_colormap_get_system() END;
 pixbuf:=Gdk.gdk_pixbuf_get_from_drawable(NIL,drawable,cm,x,y,0,0,1,1);
 IF pixbuf=NIL THEN RETURN -1 END;
 ASSERT(Gdk.gdk_pixbuf_get_n_channels(pixbuf)>=3);
 pixels:=Gdk.gdk_pixbuf_get_pixels(pixbuf); ASSERT(pixels#NIL);
 result:=ORD(pixels[0])*65536+ORD(pixels[1])*256+ORD(pixels[2]);
 GObject.g_object_unref(pixbuf);
 RETURN result
END RGBPixel;

PROCEDURE Pixel(da: Gtk.GtkDrawingArea; x,y: INTEGER): INTEGER;
 VAR result: INTEGER;
BEGIN
 result:=RGBPixel(da.window,x,y);
 ASSERT(result>=0,20);
 RETURN result
END Pixel;

PROCEDURE ReportPixel(IN name: ARRAY OF CHAR; value: INTEGER);
BEGIN Log.String(name); Log.Int(value); Log.Ln END ReportPixel;

PROCEDURE PixmapProbe(da: Gtk.GtkDrawingArea);
 VAR map: Gdk.GdkPixmap; gc: Gdk.GdkGC; color: Gdk.GdkColor;
  cm: Gdk.GdkColormap; ok: BOOLEAN; white,black: INTEGER;
BEGIN
 map:=Gdk.gdk_pixmap_new(da.window,16,16,-1); ASSERT(map#NIL);
 gc:=Gdk.gdk_gc_new(map); ASSERT(gc#NIL);
 cm:=Gdk.gdk_colormap_get_system();
 color.red:=-1; color.green:=-1; color.blue:=-1;
 ok:=Gdk.gdk_colormap_alloc_color(cm,color,1,1); ASSERT(ok);
 ReportPixel("Pixmap allocated white pixel: ",color.pixel);
 Gdk.gdk_gc_set_foreground(gc,color);
 Gdk.gdk_draw_rectangle(map,gc,1,0,0,16,16);
 ReportPixel("Pixmap white GdkImage: ",RawPixel(map,8,8));
 white:=RGBPixel(map,8,8); ReportPixel("Pixmap white RGB: ",white);
 color.red:=0; color.green:=0; color.blue:=0;
 ok:=Gdk.gdk_colormap_alloc_color(cm,color,1,1); ASSERT(ok);
 ReportPixel("Pixmap allocated black pixel: ",color.pixel);
 Gdk.gdk_gc_set_foreground(gc,color);
 Gdk.gdk_draw_rectangle(map,gc,1,0,0,16,16);
 ReportPixel("Pixmap black GdkImage: ",RawPixel(map,8,8));
 black:=RGBPixel(map,8,8); ReportPixel("Pixmap black RGB: ",black);
 IF (white<0) OR (black<0) OR (white=black) THEN
  color.red:=-1; color.green:=-1; color.blue:=-1;
  Gdk.gdk_gc_set_rgb_fg_color(gc,color);
  Gdk.gdk_draw_rectangle(map,gc,1,0,0,16,16);
  ReportPixel("Pixmap explicit RGB white: ",RGBPixel(map,8,8));
  color.red:=0; color.green:=0; color.blue:=0;
  Gdk.gdk_gc_set_rgb_fg_color(gc,color);
  Gdk.gdk_draw_rectangle(map,gc,1,0,0,16,16);
  ReportPixel("Pixmap explicit RGB black: ",RGBPixel(map,8,8))
 END;
 Gdk.gdk_gc_unref(gc); GObject.g_object_unref(map)
END PixmapProbe;
PROCEDURE Run*;
 VAR win: Gtk.GtkWindow; da: Gtk.GtkDrawingArea; p: LinPorts.Port; rd: LinPorts.Rider;
 pts: ARRAY 4 OF Ports.Point; f: Fonts.Font; w,h,i,j,res,white,black,mark,x: INTEGER;
BEGIN
 win:=Gtk.gtk_window_new(Gtk.GTK_WINDOW_TOPLEVEL);
 ASSERT(win#NIL);
 da:=Gtk.gtk_drawing_area_new(); ASSERT(da#NIL);
 Gtk.gtk_window_set_default_size(win,160,120);
 Gtk.gtk_container_add(win,da);
 Gtk.gtk_widget_show_all(win); Gtk.gtk_widget_show_now(win);
 i:=0;
 WHILE Gtk.gtk_events_pending() & (i<100) DO j:=Gtk.gtk_main_iteration(); INC(i) END;
 ASSERT(da.window#NIL);
 PixmapProbe(da);
 NEW(p); p.Init(LinFonts.pixel,FALSE); p.SetDA(da); p.SetSize(160,120);
 p.GetSize(w,h); ASSERT((w=160)&(h=120));
 rd:=p.NewRider(); ASSERT(rd.Base()=p); rd.SetRect(0,0,160,120);
 p.OpenBuffer(0,0,160,120);
 rd.DrawRect(0,0,160,120,Ports.fill,Ports.white);
 p.CloseBuffer;
 white:=RGBPixel(da.window,10,10);
 ReportPixel("LinPorts buffered white RGB: ",white);
 ReportPixel("LinPorts buffered white GdkImage: ",RawPixel(da.window,10,10));
 rd.DrawRect(10,10,40,40,Ports.fill,Ports.black);
 black:=RGBPixel(da.window,20,20);
 ReportPixel("LinPorts unbuffered black RGB: ",black);
 ReportPixel("LinPorts unbuffered black GdkImage: ",RawPixel(da.window,20,20));
 IF black=white THEN
  (* Quartz may defer direct window drawing. Test the normal paint
     lifecycle explicitly, without accepting identical pixel values. *)
  p.OpenBuffer(10,10,40,40);
  rd.DrawRect(10,10,40,40,Ports.fill,Ports.black);
  p.CloseBuffer;
  black:=RGBPixel(da.window,20,20);
  ReportPixel("LinPorts buffered black RGB: ",black);
  ReportPixel("LinPorts buffered black GdkImage: ",RawPixel(da.window,20,20))
 END;
 ASSERT((black>=0)&(white>=0)&(black#white),21);
 ASSERT(Pixel(da,5,5)=white);
 Log.String("LinPorts clipping"); Log.Ln;
 rd.SetRect(10,10,40,40);
 rd.DrawRect(0,0,60,60,Ports.fill,Ports.black);
 ASSERT(Pixel(da,5,5)=white);
 ASSERT(Pixel(da,20,20)=black);
 rd.SetRect(0,0,160,120);
 Log.String("LinPorts save/restore"); Log.Ln;
 rd.SaveRect(10,10,40,40,res); ASSERT(res=0);
 rd.DrawRect(10,10,40,40,Ports.fill,Ports.white);
 ASSERT(Pixel(da,20,20)=white);
 rd.RestoreRect(10,10,40,40,FALSE); ASSERT(Pixel(da,20,20)=black);
 rd.DrawRect(10,10,40,40,Ports.fill,Ports.white);
 rd.RestoreRect(10,10,40,40,TRUE); ASSERT(Pixel(da,20,20)=black);
 Log.String("LinPorts invert"); Log.Ln;
 rd.MarkRect(10,10,40,40,Ports.fill,Ports.invert,TRUE);
 mark:=Pixel(da,20,20); ASSERT(mark#black);
 rd.MarkRect(10,10,40,40,Ports.fill,Ports.invert,FALSE);
 ASSERT(Pixel(da,20,20)=black);
 rd.DrawRect(0,0,160,120,Ports.fill,Ports.white);
 Log.String("LinPorts shapes"); Log.Ln;
 rd.DrawOval(10,10,50,50,Ports.fill,Ports.black);
 ASSERT(Pixel(da,30,30)=black);
 pts[0].x:=60; pts[0].y:=10; pts[1].x:=90; pts[1].y:=10;
 pts[2].x:=90; pts[2].y:=40; pts[3].x:=60; pts[3].y:=40;
 rd.DrawPath(pts,4,Ports.fill,Ports.black,Ports.closedPoly);
 ASSERT(Pixel(da,75,25)=black);
 pts[0].x:=5; pts[0].y:=70; pts[1].x:=20; pts[1].y:=55;
 pts[2].x:=35; pts[2].y:=85; pts[3].x:=50; pts[3].y:=70;
 rd.DrawPath(pts,4,2,Ports.black,Ports.openBezier);
 rd.DrawLine(100,60,140,60,2,Ports.black);
 ASSERT(Pixel(da,120,60)=black);
 Log.String("LinPorts text"); Log.Ln;
 f:=Fonts.dir.Default(); ASSERT(f#NIL);
 rd.DrawString(4,100,Ports.black,"árvíz",f);
 x:=rd.CharPos(4,2,"abcd",f);
 ASSERT(x>4);
 ASSERT(rd.CharIndex(4,x,"abcd",f)=2);
 rd.SetRect(0,0,160,120);
 rd.DrawRect(0,0,160,120,Ports.fill,Ports.white);
 rd.DrawRect(10,10,40,40,Ports.fill,Ports.black);
 Log.String("LinPorts scroll"); Log.Ln;
 rd.SetRect(0,0,100,100); rd.Scroll(20,20);
 ASSERT(Pixel(da,55,55)=black);
 ASSERT(Pixel(da,120,110)=white);
 rd.SetCursor(Ports.arrowCursor);
 Kernel.Collect;
 Gtk.gtk_widget_destroy(win);
 Log.String("Original LinPorts: clipping, line, rectangle, oval, polygon, Bezier, text, mark, save/restore and scroll OK"); Log.Ln
END Run;
END NativeLinPorts.
