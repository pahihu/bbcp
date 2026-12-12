MODULE NativeNegativeDiagnostics;
IMPORT V := DevCPVarm64, M := DevCPM, Files, Kernel, Log := DevCompilerLog;

PROCEDURE Absent(dir, name: Files.Name): BOOLEAN;
 VAR f: Files.File;
BEGIN
 f := Files.dir.Old(Files.dir.This(dir), name, FALSE);
 IF f = NIL THEN RETURN TRUE END;
 f.Close; RETURN FALSE
END Absent;

PROCEDURE Reject(IN source: ARRAY OF CHAR; expected, offset: INTEGER);
 VAR number, pos: INTEGER;
BEGIN
 ASSERT(~V.CompileTextChecked(source, LEN(source$)));
 ASSERT(M.Diagnostic(0, number, pos));
 Log.String("Negative diagnostic "); Log.Int(number); Log.String(" at "); Log.Int(pos); Log.Ln;
 ASSERT((number = expected) & (pos = offset));
 ASSERT(Absent("Native/Code", "RejectProbe.ocf"));
 ASSERT(Absent("Native/Sym", "RejectProbe.osf"))
END Reject;

PROCEDURE Run*;
 CONST good = "MODULE NativeRejectProbe; PROCEDURE Check*; BEGIN ASSERT(2 + 3 = 5) END Check; END NativeRejectProbe.";
 VAR m: Kernel.Module; cmd: Kernel.Command; number, pos: INTEGER; text: ARRAY 128 OF CHAR;
BEGIN
 Reject("MODULE NativeRejectProbe; PROCEDURE Check*; BEGIN Missing END Check; END NativeRejectProbe.", 0, 57);
 Reject("MODULE NativeRejectProbe; VAR i: INTEGER; PROCEDURE Check*; BEGIN i := TRUE END Check; END NativeRejectProbe.", 113, 75);
 Reject("MODULE NativeRejectProbe; PROCEDURE F(): ARRAY 2 OF INTEGER; BEGIN END F; END NativeRejectProbe.", 54, 59);
 text := good; ASSERT(V.CompileTextChecked(text, LEN(text$)));
 ASSERT(~M.Diagnostic(0, number, pos));
 m := Kernel.ThisMod("NativeRejectProbe"); ASSERT(m # NIL);
 cmd := Kernel.ThisCommand(m, "Check"); ASSERT(cmd # NIL); cmd();
 Kernel.UnloadMod(m);
 Log.String("Diagnostics: rejection without output and successful subsequent compile OK"); Log.Ln
END Run;

END NativeNegativeDiagnostics.
