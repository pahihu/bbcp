MODULE NativeStdRasters;
IMPORT Files, Kernel, StdRasters, StdRastersPng, Log:=DevCompilerLog;
PROCEDURE Run*;
VAR b: POINTER TO ARRAY OF BYTE; f: Files.File; w: Files.Writer; r: Files.Reader;
    img: StdRasters.Image; dst: ARRAY 8 OF INTEGER;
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

    Log.String("PNG fixture"); Log.Ln; f:=Files.dir.Temp(); ASSERT(f#NIL);
    w:=f.NewWriter(NIL); w.WriteBytes(b,0,LEN(b)); r:=f.NewReader(NIL); r.SetPos(0);
    Log.String("PNG scan"); Log.Ln; img:=StdRastersPng.ScanPng(r); IF img=NIL THEN Log.String("Scan returned NIL"); Log.Ln END; ASSERT(img#NIL); Log.String("image returned"); Log.Ln;
    ASSERT((img.width=2)&(img.height=1)&(img.dpiX=96)&(img.dpiY=96)); ASSERT(img.data=NIL);
    Log.String("PNG decode"); Log.Ln; r.SetPos(0); img:=StdRastersPng.LoadPng(r); ASSERT(img#NIL); Log.String("image returned"); Log.Ln;
    ASSERT((img.width=2)&(img.height=1)); ASSERT(img.data#NIL);
    ASSERT(img.data[0]=0FF0000FFH); ASSERT(img.data[1]=08000FF00H);
    Kernel.Collect;
    Log.String("PNG scale"); Log.Ln; StdRasters.Scale(img.data,2,1,0,0,2,1,dst,4,2,0,0,4,2,StdRasters.swap,StdRasters.nearest);
    ASSERT(dst[0]=0FFFF0000H); ASSERT(dst[2]=08000FF00H);
    Log.String("Original StdRasters/StdInflate/StdRastersPng: PNG scan, software decode and channel-swapped scaling OK"); Log.Ln
END Run;
END NativeStdRasters.
