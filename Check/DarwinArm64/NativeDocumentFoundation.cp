MODULE NativeDocumentFoundation;
IMPORT SYSTEM, Math, Strings, Dialog, Kernel, DarwinPlatformHooks, DevCompilerLog;
VAR reports: INTEGER;
PROCEDURE Viewer;
 VAR pc, sp, fp, val: SYSTEM.ADDRESS; err: INTEGER; recursive: BOOLEAN;
BEGIN
 DarwinPlatformHooks.GetTrapInfo(pc, sp, fp, err, val, recursive);
 ASSERT(err = 143); INC(reports)
END Viewer;
PROCEDURE BadSqrt(a,b,c: SYSTEM.ADDRESS);
 VAR x: REAL;
BEGIN x := Math.Sqrt(-1.0); ASSERT(FALSE) END BadSqrt;
PROCEDURE Run*;
 VAR x, y, z: REAL; n, res: INTEGER; s: Dialog.String;
     l: Dialog.List; t: Dialog.Tree; root, child: Dialog.TreeNode;
BEGIN
 ASSERT(ABS(Math.Pi()-3.141592653589793)<1.0E-15);
 ASSERT(Math.Eps()=2.220446049250313E-16);
 ASSERT(Math.Sqrt(9.0)=3.0);
 ASSERT(ABS(Math.Ln(Math.Exp(1.0))-1.0)<1.0E-15);
 ASSERT(Math.Power(2.0,3.0)=8.0);
 ASSERT(Math.IntPower(2.0,-3)=0.125);
 ASSERT(Math.IntPower(1.0,MIN(INTEGER))=1.0);
 ASSERT(Math.Ln(0.0)=-INF); ASSERT(Math.Exp(-INF)=0.0);
 ASSERT(Math.ArcTanh(1.0)=INF); ASSERT(Math.Tanh(-INF)=-1.0);
 ASSERT(Math.Round(-1.5)=-1.0); ASSERT(Math.Round(1.5)=2.0);
 ASSERT(Math.Floor(-1.25)=-2.0); ASSERT(Math.Ceiling(-1.25)=-1.0);
 ASSERT(Math.Frac(-1.25)=-0.25); ASSERT(Math.Mod1(-1.25)=0.75);
 x := Math.CopySign(0.0,-1.0); ASSERT(Math.SignBit(x)); ASSERT(Math.SignBit(Math.Sign(x)));
 ASSERT(Math.Power(x,-3.0)=INF); ASSERT(~Math.SignBit(Math.Power(x,3.0)));
 y := Math.Real(1.5,MAX(INTEGER)); ASSERT(Math.IsNaN(y));
 ASSERT(Math.Exponent(y)=MAX(INTEGER)); ASSERT(Math.Mantissa(y)=1.5);
 ASSERT(Math.IsNaN(Math.Sqrt(y))); ASSERT(Math.IsNaN(Math.Power(1.0,y)));
 ASSERT(Math.Real(-1.0,MAX(INTEGER))=-INF);
 x := Math.Real(1.0,-1074); ASSERT(x>0.0); ASSERT(Math.Exponent(x)=-1074);
 ASSERT(Math.Mantissa(x)=1.0);
 Math.SinCos(9223372036854775808.0,y,z); ASSERT((y=0.0)&(z=1.0));
 Kernel.InstallTrapViewer(Viewer); Kernel.Try(BadSqrt,0,0,0);
 Kernel.InstallTrapViewer(NIL); ASSERT(reports=1);
 Strings.IntToString(-12345,s); ASSERT(s="-12345");
 Strings.StringToInt(s,n,res); ASSERT((res=0)&(n=-12345));
 Strings.StringToReal("12.5",x,res); ASSERT((res=0)&(x=12.5));
 Strings.RealToString(Math.Real(1.5,MAX(INTEGER)),s); ASSERT(s="nan");
 Strings.RealToString(INF,s); ASSERT(s="inf");
 Strings.ToUpper("abc",s); ASSERT(s="ABC");
 l.SetLen(2); l.SetItem(0,"first"); l.SetItem(1,"second");
 Kernel.Collect; l.GetItem(1,s); ASSERT(s="second");
 root:=t.NewChild(NIL,0,"root"); child:=t.NewChild(root,0,"child");
 ASSERT(t.NofNodes()=2); ASSERT(t.Parent(child)=root); ASSERT(t.Child(root,0)=child);
 Dialog.MapString("literal",s); ASSERT(s="literal");
 Dialog.MapString("#System:About BlackBox",s); ASSERT((Dialog.mapRes=0)&(s="About BlackBox"));
 Dialog.MapString("#System:&Open Stationery...",s); ASSERT((Dialog.mapRes=0)&(s="Open As Copy..."));
 Kernel.Collect; Dialog.MapString("#System:&Cut",s); ASSERT((Dialog.mapRes=0)&(s="Cu&t"));
 Dialog.MapString("#NativeProbe:&Open Stationery...",s); ASSERT((Dialog.mapRes=0)&(s="Open As Copy..."));
 DevCompilerLog.String("Native Math, original Strings and Dialog passed"); DevCompilerLog.Ln
END Run;
END NativeDocumentFoundation.
