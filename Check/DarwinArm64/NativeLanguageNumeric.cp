MODULE NativeLanguageNumeric;
IMPORT SYSTEM, Math, Log := DevCompilerLog, DirectCompound, DirectParams, DirectStrings;
PROCEDURE Mixed(a,b,c,d,e,f,g,h,i,j: REAL; n: INTEGER): REAL;
BEGIN RETURN a+2*b+3*c+4*d+5*e+6*f+7*g+8*h+9*i+10*j+n END Mixed;
PROCEDURE Identity(x: REAL): REAL;
BEGIN RETURN x END Identity;
PROCEDURE Factorial(n: INTEGER): LONGINT;
BEGIN IF n=0 THEN RETURN 1 ELSE RETURN n*Factorial(n-1) END END Factorial;
PROCEDURE Capture(VAR a: INTEGER; n: INTEGER): INTEGER;
VAR total: INTEGER;
 PROCEDURE Step(k: INTEGER): INTEGER;
  PROCEDURE Update(): INTEGER;
  BEGIN INC(a,k); INC(total,a); RETURN total END Update;
 BEGIN IF k=0 THEN RETURN total ELSE RETURN Update()+Step(k-1) END END Step;
BEGIN total:=0; RETURN Step(n) END Capture;
PROCEDURE Floating*;
VAR x,y,z: REAL; s,t: SHORTREAL; i: INTEGER; l: LONGINT;
BEGIN
 x:=Identity(6.25); y:=2.5;
 ASSERT(x+y=8.75); ASSERT(x-y=3.75); ASSERT(x*y=15.625); ASSERT(x/y=2.5);
 ASSERT((x>y)&(y<x)&(x>=x)&(y<=y)&(x#y));
 s:=SHORT(x); t:=SHORT(y); ASSERT(s/t=2.5);
 i:=-16777217; l:=001FFFFFFFFFFFFFL; (* 2^53-1, hexadecimal LONGINT literal *)
 x:=i; ASSERT(x=-16777217.0); s:=SHORT(x); ASSERT(s=-16777216.0);
 x:=l; ASSERT(SYSTEM.VAL(LONGINT,x)=433FFFFFFFFFFFFFL);
 x:=-3.75; ASSERT(ENTIER(x)=-4);
 x:=Mixed(1,2,3,4,5,6,7,8,9,10,5); ASSERT(x=390);
 x:=Identity(1)+ (Identity(2)+(Identity(3)+(Identity(4)+(Identity(5)+(Identity(6)+(Identity(7)+(Identity(8)+(Identity(9)+Identity(10)))))))));
 ASSERT(x=55);
 x:=SYSTEM.VAL(REAL,8000000000000000L); ASSERT(x=0.0); ASSERT(Math.SignBit(x));
 x:=Math.Real(1.5,MAX(INTEGER)); ASSERT(Math.IsNaN(x));
 y:=Identity(INF); z:=Identity(-INF); ASSERT(y>1.0); ASSERT(z<0.0);
 Log.String("Floating arithmetic, conversions, FP argument stack and IEEE values OK"); Log.Ln
END Floating;
PROCEDURE Procedures*;
VAR a: INTEGER;
BEGIN
 ASSERT(DirectCompound.Main()=37);
 ASSERT(DirectParams.Main()=37);
 ASSERT(Factorial(15)=13077775800L); (* 15! in hexadecimal *)
 a:=1; ASSERT(Capture(a,3)=48); ASSERT(a=7);
 Log.String("Nested procedures, recursion, structured parameter copies and static links OK"); Log.Ln
END Procedures;
PROCEDURE Strings*;
BEGIN
 ASSERT(DirectStrings.Main()=37);
 Log.String("String literals, Unicode, value and IN parameters, comparison and termination OK"); Log.Ln
END Strings;
PROCEDURE Run*;
BEGIN Floating; Procedures; Strings END Run;
END NativeLanguageNumeric.
