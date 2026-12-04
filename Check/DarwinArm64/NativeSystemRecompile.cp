MODULE NativeSystemRecompile;
IMPORT V:=DevCPVarm64;
BEGIN
 V.CompileOCF("Kernel.cp");
 V.CompileOCF("DarwinKernelLib.cp");
 V.CompileOCF("DarwinPlatformHooks.cp");
 V.CompileOCF("DarwinPlatform.cp");
 V.CompileOCF("Files.cp");
 V.CompileOCF("DarwinBootFiles.cp");
 V.CompileOCF("Loader.cp");
 V.CompileOCF("Utf.cp");
 V.CompileOCF("Librarian.cp");
 V.CompileOCF("CompilerLog.cp");
 V.CompileOCF("ScannerMath.cp");
 V.CompileOCF("ScannerChars.cp");
 V.CompileOCF("CompilerDates.cp")
END NativeSystemRecompile.
