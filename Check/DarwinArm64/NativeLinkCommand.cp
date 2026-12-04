MODULE NativeLinkCommand;
IMPORT L:=DevCPLinkArm64, M:=DevCPMachO;
PROCEDURE Link*;
VAR im: L.Image;
BEGIN
 im:=L.New();
 L.Add(im,"System/Code/Kernel.ocf");
 L.Add(im,"Darwin/Code/PlatformHooks.ocf");
 L.Add(im,"Darwin/Code/Platform.ocf");
 L.Add(im,"System/Code/Files.ocf");
 L.Add(im,"Darwin/Code/BootFiles.ocf");
 L.Add(im,"Std/Code/Loader.ocf");
 L.Add(im,"System/Code/Utf.ocf");
 L.Add(im,"System/Code/Librarian.ocf");
 L.Add(im,"Dev/Code/CompilerLog.ocf");
 L.Add(im,"Dev/Code/CPM.ocf");
 L.Add(im,"Dev/Code/CPT.ocf");
 L.Add(im,"Dev/Code/ScannerMath.ocf");
 L.Add(im,"Dev/Code/ScannerChars.ocf");
 L.Add(im,"Dev/Code/CPS.ocf");
 L.Add(im,"Dev/Code/CPB.ocf");
 L.Add(im,"Dev/Code/CPP.ocf");
 L.Add(im,"Dev/Code/CompilerDates.ocf");
 L.Add(im,"Dev/Code/CPEarm64.ocf");
 L.Add(im,"Dev/Code/CPLP64.ocf");
 L.Add(im,"Dev/Code/CPLarm64.ocf");
 L.Add(im,"Dev/Code/CPCarm64.ocf");
 L.Add(im,"Dev/Code/CPVarm64.ocf");
 L.Add(im,"Dev/Code/CPLinkArm64.ocf");
 L.Add(im,"Dev/Code/CPMachO.ocf");
 L.Add(im,"Dev/Code/CPCommand.ocf");
 ASSERT(M.WriteCommandImage(im,"bbcp-command.macho","DevCPCommand"))
END Link;
END NativeLinkCommand.
