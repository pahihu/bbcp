MODULE NativeLinPixbuf;
IMPORT SYSTEM, Kernel, P:=LinGdkPixbuf, Gdk:=LinGtk2Gdk, O:=LinGtk2GObject,
    GLib:=LinGtk2GLib, C:=LinCairo, Log:=DevCompilerLog;
PROCEDURE Decode(valid: BOOLEAN): Gdk.GdkPixbuf;
VAR b: POINTER TO ARRAY OF BYTE; bytes: P.GBytes; stream: P.GInputStream;
    err: GLib.GError; p: Gdk.GdkPixbuf;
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
    IF ~valid THEN b[0]:=0 END;
    bytes:=P.g_bytes_new(SYSTEM.ADR(b[0]),LEN(b)); ASSERT(bytes#NIL);
    b[0]:=0; b:=NIL; Kernel.Collect;
    stream:=P.g_memory_input_stream_new_from_bytes(bytes); ASSERT(stream#NIL);
    err:=NIL; p:=P.new_from_stream(stream,NIL,SYSTEM.ADR(err));
    O.g_object_unref(SYSTEM.VAL(O.GObject,stream)); P.g_bytes_unref(bytes);
    IF valid THEN ASSERT((p#NIL)&(err=NIL))
    ELSE ASSERT((p=NIL)&(err#NIL)); GLib.g_error_free(err) END;
    RETURN p
END Decode;
PROCEDURE Run*;
VAR p,q: Gdk.GdkPixbuf; pixels: Gdk.RGBBytes; dpi: P.PString;
    surface: C.cairo_surface_t; cr: C.cairo_t; a: SYSTEM.ADDRESS; pixel: INTEGER;
BEGIN
    p:=Decode(TRUE); ASSERT(P.get_width(p)=2); ASSERT(P.get_height(p)=1);
    dpi:=P.get_option(p,"x-dpi"); ASSERT((dpi#NIL)&(dpi$="96"));
    pixels:=Gdk.gdk_pixbuf_get_pixels(p); ASSERT(pixels#NIL);
    ASSERT((ORD(pixels[0])=255)&(ORD(pixels[1])=0)&(ORD(pixels[3])=255));
    ASSERT((ORD(pixels[4])=0)&(ORD(pixels[5])=255)&(ORD(pixels[7])=128));
    ASSERT(P.get_rowstride(p)>=8);
    q:=P.scale_simple(p,4,2,P.GDK_INTERP_NEAREST); ASSERT(q#NIL);
    ASSERT((P.get_width(q)=4)&(P.get_height(q)=2));
    O.g_object_unref(p); p:=NIL; Kernel.Collect;
    surface:=C.cairo_image_surface_create(C.CAIRO_FORMAT_ARGB32,4,2);
    ASSERT(C.cairo_surface_status(surface)=0);
    cr:=C.cairo_create(surface);
    Gdk.gdk_cairo_set_source_pixbuf(SYSTEM.VAL(Gdk.t,cr),q,0,0);
    Gdk.cairo_paint(SYSTEM.VAL(Gdk.t,cr)); C.cairo_surface_flush(surface);
    a:=C.cairo_image_surface_get_data(surface); ASSERT(a#0);
    SYSTEM.GET(a,pixel); ASSERT(pixel=0FFFF0000H);
    SYSTEM.GET(a+8,pixel); ASSERT(pixel=080008000H);
    ASSERT(C.cairo_image_surface_get_stride(surface)>=16);
    C.cairo_destroy(cr); C.cairo_surface_destroy(surface); O.g_object_unref(q);
    p:=Decode(FALSE); ASSERT(p=NIL);
    Log.String("Original LinGdkPixbuf: PNG bytes, DPI, RGBA, scaling, Cairo readback, error and GC OK"); Log.Ln
END Run;
END NativeLinPixbuf.
