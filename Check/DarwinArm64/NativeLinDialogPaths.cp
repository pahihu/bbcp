MODULE NativeLinDialogPaths;
IMPORT Kernel, Files, Converters, LinDialogPaths, Log:=DevCompilerLog;
PROCEDURE Run*;
 VAR name: Files.Name; path: ARRAY 1024 OF CHAR; tiny: ARRAY 4 OF CHAR;
 long: ARRAY 300 OF CHAR; i: INTEGER; conv: Converters.Converter;
BEGIN
 LinDialogPaths.SplitFileName("/tmp/report.txt",name,path);
 ASSERT((name="report.txt")&(path="/tmp"));
 LinDialogPaths.SplitFileName("/report.txt",name,path);
 ASSERT((name="report.txt")&(path="/"));
 LinDialogPaths.SplitFileName("report.txt",name,path);
 ASSERT((name="report.txt")&(path=""));
 LinDialogPaths.SplitFileName("relative/report.txt",name,path);
 ASSERT((name="report.txt")&(path="relative"));
 LinDialogPaths.SplitFileName("/tmp/",name,path);
 ASSERT((name="")&(path=""));
 LinDialogPaths.SplitFileName("",name,path);
 ASSERT((name="")&(path=""));
 LinDialogPaths.SplitFileName("/tmp/a",name,tiny);
 ASSERT((name="")&(tiny=""));
 FOR i:=0 TO 298 DO long[i]:="a" END; long[299]:=0X;
 LinDialogPaths.SplitFileName(long,name,path); ASSERT((name="")&(path=""));
 long[0]:="/"; LinDialogPaths.SplitFileName(long,name,path); ASSERT((name="")&(path=""));
 Converters.Register("Test.Import","Test.Export","Test.Store","witness",{});
 name:="file.witness"; LinDialogPaths.FindConverter(name,conv);
 ASSERT((conv#NIL)&(conv.fileType="witness"));
 name:="file.01234567890123456789"; LinDialogPaths.FindConverter(name,conv); ASSERT(conv=NIL);
 name:="file"; LinDialogPaths.FindConverter(name,conv); ASSERT(conv=NIL);
 name:=".witness"; LinDialogPaths.FindConverter(name,conv); ASSERT(conv=NIL);
 name:="file."; LinDialogPaths.FindConverter(name,conv); ASSERT(conv=NIL);
 Kernel.Collect;
 name:="second.witness"; LinDialogPaths.FindConverter(name,conv); ASSERT(conv#NIL);
 Log.String("Original LinDialog paths: root, relative, bounded split and converter lookup OK"); Log.Ln
END Run;
END NativeLinDialogPaths.
