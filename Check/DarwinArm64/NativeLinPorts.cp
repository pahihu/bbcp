MODULE NativeLinPorts;
IMPORT Kernel, Ports, Fonts, LinPorts, LinFonts, Gtk:=LinGtk2Gtk,
 Gdk:=LinGtk2Gdk, Log:=DevCompilerLog;
PROCEDURE Pixel(da: Gtk.GtkDrawingArea; x,y: INTEGER): INTEGER;
 VAR image: Gdk.GdkImage; result: INTEGER;
BEGIN
 image:=Gdk.gdk_drawable_get_image(da.window,x,y,1,1);
 ASSERT(image#NIL,20);
 result:=Gdk.gdk_image_get_pixel(image,0,0);
 Gdk.gdk_image_unref(image);
 RETURN result
END Pixel;
PROCEDURE ReportPixel(IN name: ARRAY OF CHAR; value: INTEGER);
BEGIN Log.String(name); Log.Int(value); Log.Ln END ReportPixel;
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
 NEW(p); p.Init(LinFonts.pixel,FALSE); p.SetDA(da); p.SetSize(160,120);
 p.GetSize(w,h); ASSERT((w=160)&(h=120));
 rd:=p.NewRider(); ASSERT(rd.Base()=p); rd.SetRect(0,0,160,120);
 p.OpenBuffer(0,0,160,120);
 rd.DrawRect(0,0,160,120,Ports.fill,Ports.white);
 p.CloseBuffer;
 white:=Pixel(da,10,10);
 ReportPixel("LinPorts buffered white pixel: ",white);
 rd.DrawRect(10,10,40,40,Ports.fill,Ports.black);
 black:=Pixel(da,20,20);
 ReportPixel("LinPorts unbuffered black pixel: ",black);
 IF black=white THEN
  (* Quartz may defer direct window drawing. Test the normal paint
     lifecycle explicitly, without accepting identical pixel values. *)
  p.OpenBuffer(10,10,40,40);
  rd.DrawRect(10,10,40,40,Ports.fill,Ports.black);
  p.CloseBuffer;
  black:=Pixel(da,20,20);
  ReportPixel("LinPorts buffered black pixel: ",black)
 END;
 ASSERT(black#white,21);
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
