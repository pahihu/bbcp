MODULE NativeGuiCompile;
IMPORT DevGuiCompile, Kernel, Log, Files;
PROCEDURE Run*;
VAR name: Files.Name; m: Kernel.Module; cmd: Kernel.Command;
BEGIN
 name:="HelloArm64.cp";
 ASSERT(DevGuiCompile.CompileFile(name));
 m:=Kernel.ThisMod("DevHelloArm64"); ASSERT(m#NIL);
 cmd:=Kernel.ThisCommand(m,"Run"); ASSERT(cmd#NIL); cmd()
END Run;
END NativeGuiCompile.
