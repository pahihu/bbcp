MODULE NativePrefStartup;
IMPORT Kernel;
VAR appStartupProcedure*: Kernel.Name; started-: BOOLEAN;
PROCEDURE Setup*;
BEGIN started:=TRUE END Setup;
BEGIN appStartupProcedure:="NativePrefStartup.Setup"
END NativePrefStartup.
