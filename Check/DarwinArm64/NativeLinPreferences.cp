MODULE NativeLinPreferences;
IMPORT SYSTEM, Kernel, Dialog, StdInterpreter, NativePrefStartup, StdRegistry, LinRegistry, LinLang,
    Dates, LinDates, Host:=DarwinDateNative, Log:=DevCompilerLog;
PROCEDURE Write*;
VAR s: ARRAY 64 OF CHAR; n,res: INTEGER; b: BOOLEAN;
    a,bv: ARRAY 4 OF INTEGER; lang: Dialog.Language;
BEGIN
    ASSERT(StdRegistry.Ready()); ASSERT(NativePrefStartup.started); ASSERT(Dialog.metricSystem);
    ASSERT(LinLang.lang="hu"); ASSERT(LinLang.enc="UTF-8");
    ASSERT(Dialog.language="hu");
    StdRegistry.ReadString("missing",s,res); ASSERT(res#0);
    StdRegistry.WriteString("text","árvíztűrő");
    StdRegistry.WriteInt("number",-123456);
    StdRegistry.WriteBool("flag",TRUE);
    a[0]:=-15; a[1]:=0; a[2]:=32768; a[3]:=42;
    StdRegistry.WriteIntList("list",a);
    StdRegistry.WriteString("text","második");
    StdRegistry.WriteString("text","második");
    StdRegistry.ReadString("text",s,res); ASSERT((res=0)&(s="második"));
    StdRegistry.ReadInt("number",n,res); ASSERT((res=0)&(n=-123456));
    StdRegistry.ReadBool("flag",b,res); ASSERT((res=0)&b);
    StdRegistry.ReadIntList("list",bv,res); ASSERT((res=0)&(bv[0]=-15)&(bv[1]=0)&(bv[2]=32768)&(bv[3]=42));
    lang:="de"; Dialog.SetLanguage(lang,Dialog.persistent);
    ASSERT(Dialog.language="de");
    Kernel.Collect;
    Log.String("Original LinRegistry and LinLang: write/update, typed values, UTF-8 HOME, locale and persistence OK"); Log.Ln
END Write;
PROCEDURE Read*;
VAR s: ARRAY 64 OF CHAR; tiny: ARRAY 2 OF CHAR; n,res: INTEGER; b: BOOLEAN; a: ARRAY 4 OF INTEGER;
BEGIN
    ASSERT(StdRegistry.Ready()); ASSERT(NativePrefStartup.started); ASSERT(Dialog.language="de"); ASSERT(LinLang.lang="hu");
    StdRegistry.ReadString("text",s,res); ASSERT((res=0)&(s="második"));
    StdRegistry.ReadInt("number",n,res); ASSERT((res=0)&(n=-123456));
    StdRegistry.ReadBool("flag",b,res); ASSERT((res=0)&b);
    StdRegistry.ReadIntList("list",a,res); ASSERT((res=0)&(a[0]=-15)&(a[1]=0)&(a[2]=32768)&(a[3]=42));
    StdRegistry.ReadString("text",tiny,res); ASSERT(res#0);
    Kernel.Collect;
    Log.String("Original LinRegistry and LinLang: persisted values restored in a new process OK"); Log.Ln
END Read;
PROCEDURE DateTime*;
VAR d,u: Dates.Date; t,ut: Dates.Time; bias: INTEGER; s: ARRAY 128 OF CHAR; tm: Host.tmDesc;
BEGIN
    ASSERT(SIZE(Host.tmDesc)=56);
    ASSERT(SYSTEM.ADR(tm.tm_gmtoff)-SYSTEM.ADR(tm)=40);
    ASSERT(SYSTEM.ADR(tm.tm_zone)-SYSTEM.ADR(tm)=48);
    Dates.GetDateTime(d,t); Dates.GetUTCDateTime(u,ut);
    ASSERT(Dates.ValidDate(d)&Dates.ValidDate(u)&Dates.ValidTime(t)&Dates.ValidTime(ut));
    Dates.GetUTCBias(bias); ASSERT(bias=0);
    d.year:=2000; d.month:=2; d.day:=29;
    Dates.DateToString(d,Dates.long,s); ASSERT(s="Tuesday, February 29, 2000");
    Dates.DateToString(d,Dates.short,s); ASSERT(s# "");
    t.hour:=13; t.minute:=14; t.second:=15;
    Dates.TimeToString(t,s); ASSERT(s="13:14:15");
    Log.String("Original LinDates: LP64 tm, local/UTC date, UTC bias and formatting OK"); Log.Ln
END DateTime;
PROCEDURE Bias*;
VAR bias: INTEGER;
BEGIN Dates.GetUTCBias(bias); ASSERT(bias=300); Log.String("Original LinDates: nonzero timezone bias OK"); Log.Ln
END Bias;
PROCEDURE Fallback*;
BEGIN
    ASSERT(StdRegistry.Ready()); ASSERT(LinLang.lang=""); ASSERT(LinLang.enc="ASCII");
    ASSERT(Dialog.language="");
    Log.String("Original LinLang: C locale fallback OK"); Log.Ln
END Fallback;
END NativeLinPreferences.
