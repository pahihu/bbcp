MODULE NativeStdInterpreter;
IMPORT Kernel, Dialog, StdInterpreter, Log:=DevCompilerLog;
TYPE Reporter = POINTER TO RECORD (Dialog.ShowHook) END;
VAR calls, messages: INTEGER;
PROCEDURE (h: Reporter) ShowParamMsg(IN str,p0,p1,p2: ARRAY OF CHAR);
BEGIN ASSERT(str[0]="W"); INC(messages) END ShowParamMsg;
PROCEDURE (h: Reporter) ShowParamStatus(IN str,p0,p1,p2: ARRAY OF CHAR);
BEGIN END ShowParamStatus;
PROCEDURE Zero*;
BEGIN INC(calls) END Zero;
PROCEDURE Values*(b: BYTE; s: SHORTINT; i: INTEGER; l: LONGINT; r: REAL; sr: SHORTREAL; flag: BOOLEAN);
BEGIN
    ASSERT((b=-12)&(s=-1234)&(i=123456)&(l=-42));
    ASSERT((r=2.5)&(sr=1.25)&flag);
    INC(calls)
END Values;
PROCEDURE StringArg*(IN s: ARRAY OF CHAR);
BEGIN ASSERT(s="hello world"); INC(calls) END StringArg;
PROCEDURE Run*;
VAR res: INTEGER; reporter: Reporter;
BEGIN
    calls:=0;
    Dialog.Call("NativeStdInterpreter.Zero","",res); ASSERT((res=0)&(calls=1));
    Dialog.Call("NativeStdInterpreter.Values(-12,-1234,123456,-42,2.5,1.25,TRUE)","",res);
    ASSERT((res=0)&(calls=2));
    Dialog.Call("NativeStdInterpreter.StringArg('hello world')","",res);
    ASSERT((res=0)&(calls=3));
    Dialog.Call("NativeStdInterpreter.Zero; NativeStdInterpreter.Zero","",res);
    ASSERT((res=0)&(calls=5));
    Dialog.Call("NativeStdInterpreter.Values(200,-1234,123456,-42,2.5,1.25,TRUE)","",res);
    ASSERT((res#0)&(calls=5));
    Dialog.Call("NativeStdInterpreter.Zero(1)","",res); ASSERT((res#0)&(calls=5));
    Dialog.Call("NativeStdInterpreter.Missing","",res); ASSERT((res#0)&(calls=5));
    Dialog.Call("NativeStdInterpreter.","",res); ASSERT((res#0)&(calls=5));
    NEW(reporter); Dialog.SetShowHook(reporter); messages:=0;
    Dialog.Call("NativeStdInterpreter.Zero(1)","Witness error",res);
    ASSERT((res#0)&(calls=5)&(messages=1));
    Kernel.Collect;
    Log.String("Original StdInterpreter: numeric, boolean, string, sequence and rejected parameters OK"); Log.Ln
END Run;
END NativeStdInterpreter.
