MODULE NativeCommandWitness;
IMPORT Log:=DevCompilerLog;
PROCEDURE Test*;
BEGIN Log.String("Command executed"); Log.Ln END Test;
PROCEDURE NotCommand*(x: INTEGER);
BEGIN ASSERT(x=0) END NotCommand;
BEGIN Log.String("Module initialized"); Log.Ln
CLOSE Log.String("Module closed"); Log.Ln
END NativeCommandWitness.
