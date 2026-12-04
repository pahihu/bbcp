MODULE NativeStaticLink;
IMPORT L:=DevCPLinkArm64, Log:=DevCompilerLog;
VAR im: L.Image; offset,site,previous: LONGINT; size,cursor,rebase,foreign: INTEGER;
    executable: BOOLEAN; binding: L.Name; bytes: ARRAY 4 OF BYTE;
BEGIN
 im:=L.New();
 L.Add(im,"System/Code/Kernel.ocf");
 L.Add(im,"Darwin/Code/PlatformHooks.ocf");
 L.Add(im,"Darwin/Code/Platform.ocf");
 L.Add(im,"System/Code/Files.ocf");
 L.Add(im,"Darwin/Code/BootFiles.ocf");
 L.Add(im,"Std/Code/Loader.ocf");
 L.Seal(im); ASSERT(L.SegmentCount(im)=24);
 L.SegmentInfo(im,2,offset,size,executable);
 ASSERT((offset=200000L)&(size>4)&executable);
 site:=L.ExportOffset(im,"Kernel","ThisMod"); ASSERT((site>=offset)&(site-offset<size));
 L.ReadSegment(im,2,SHORT(site-offset),4,bytes);
 ASSERT((bytes[0]#0) OR (bytes[1]#0) OR (bytes[2]#0) OR (bytes[3]#0));
 cursor:=0; previous:=-1;
 WHILE L.NextFixup(im,cursor,site,binding) DO
  ASSERT(site>previous); previous:=site;
  IF binding="" THEN INC(rebase) ELSE INC(foreign) END
 END;
 Log.String("rebase sites: "); Log.Int(rebase); Log.Ln;
 Log.String("foreign sites: "); Log.Int(foreign); Log.Ln;
 ASSERT(L.WriteHeader(im,"native-image.h"))
END NativeStaticLink.
