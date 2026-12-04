MODULE NativeMachO;
IMPORT M:=DevCPMachO, C:=DevCPCarm64;
VAR code: C.Code;
BEGIN
 ASSERT(M.Compile("DirectSmoke.cp","DirectSmoke.macho"));
 ASSERT(M.Compile("DirectCompound.cp","DirectCompound.macho"));
 ASSERT(M.Compile("DirectStrings.cp","DirectStrings.macho"));
 ASSERT(~M.Compile("DirectSmoke.cp","DirectSmoke.cp"));
 ASSERT(~M.Compile("Parsed.cp","Rejected.macho"));
 ASSERT(~M.Write(NIL,"Rejected.macho"));
 code:=C.New(4,4,4,4); C.Emit(code,0D65F03C0H);
 ASSERT(~M.Write(code,"Rejected.macho"));
 code:=C.New(4,4,4,4); C.ExternalBranch(code,TRUE,0,0); C.Resolve(code);
 ASSERT(~M.Write(code,"Rejected.macho"))
END NativeMachO.
