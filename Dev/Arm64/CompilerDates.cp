MODULE DevCompilerDates;
IMPORT S:=SYSTEM, Host:=DarwinKernelLib;
TYPE Date*=RECORD year*,month*,day*: INTEGER END;
 Time*=RECORD hour*,minute*,second*: INTEGER END;
PROCEDURE GetDate*(OUT d: Date);
VAR a: ARRAY 6 OF SHORTINT;
BEGIN ASSERT(Host.LoadTime(S.ADR(a[0]))#0); d.year:=a[0]; d.month:=a[1]; d.day:=a[2] END GetDate;
PROCEDURE GetTime*(OUT t: Time);
VAR a: ARRAY 6 OF SHORTINT;
BEGIN ASSERT(Host.LoadTime(S.ADR(a[0]))#0); t.hour:=a[3]; t.minute:=a[4]; t.second:=a[5] END GetTime;
END DevCompilerDates.
