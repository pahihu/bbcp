MODULE NativeLinMechanisms;
IMPORT Kernel, Views, Ports, Models, Documents, Containers, Properties, Mechanisms,
 LinFonts, LinPorts, LinMechanisms, Log:=DevCompilerLog;
TYPE TestView = POINTER TO RECORD (Views.View) fixed: BOOLEAN END;
     TestContext = POINTER TO RECORD (Models.Context) END;
PROCEDURE (c: TestContext) ThisModel(): Models.Model;
BEGIN RETURN NIL END ThisModel;
PROCEDURE (c: TestContext) Normalize(): BOOLEAN;
BEGIN RETURN TRUE END Normalize;
PROCEDURE (c: TestContext) GetSize(OUT w,h: INTEGER);
BEGIN w:=100*Ports.point; h:=80*Ports.point END GetSize;
PROCEDURE (v: TestView) Restore(f: Views.Frame; l,t,r,b: INTEGER);
BEGIN END Restore;
PROCEDURE (v: TestView) HandlePropMsg(VAR msg: Properties.Message);
BEGIN
 WITH msg: Properties.ResizePref DO msg.fixed:=v.fixed ELSE END
END HandlePropMsg;
PROCEDURE Run*;
 VAR p: LinPorts.Port; root: Views.RootFrame; doc: Documents.Document;
 v: TestView; ctx: TestContext; c: Containers.Controller; l,t,r,b,u,s,mx,my: INTEGER;
BEGIN
 NEW(p); p.Init(LinFonts.pixel,FALSE); p.SetSize(160,120);
 NEW(v); doc:=Documents.dir.New(v,100*Ports.point,80*Ports.point);
 NEW(ctx); doc.InitContext(ctx);
 NEW(root); root.ConnectTo(p); Views.SetRoot(root,doc,FALSE,{}); Views.AdaptRoot(root);
 c:=doc.ThisController(); c.SetOpts({});
 l:=20*Ports.point; t:=20*Ports.point; r:=100*Ports.point; b:=80*Ports.point;
 u:=root.dot; s:=Ports.point*11 DIV 2-2*u;
 mx:=(l+r-s) DIV 2; my:=(t+b-s) DIV 2;
 ASSERT(Mechanisms.FocusBorderCursor(root,v,l,t,r,b,l-s,t-s)=LinPorts.resizeLCursor);
 ASSERT(Mechanisms.FocusBorderCursor(root,v,l,t,r,b,r,t-s)=LinPorts.resizeRCursor);
 ASSERT(Mechanisms.FocusBorderCursor(root,v,l,t,r,b,mx,t-s)=LinPorts.resizeVCursor);
 ASSERT(Mechanisms.FocusBorderCursor(root,v,l,t,r,b,l-s,my)=LinPorts.resizeHCursor);
 ASSERT(Mechanisms.FocusBorderCursor(root,v,l,t,r,b,(l+r) DIV 2,(t+b) DIV 2)=Mechanisms.inside);
 ASSERT(Mechanisms.FocusBorderCursor(root,v,l,t,r,b,0,0)=Mechanisms.outside);
 ASSERT(Mechanisms.SelBorderCursor(root,v,l,t,r,b,l-u,t-u)=LinPorts.resizeLCursor);
 ASSERT(Mechanisms.SelBorderCursor(root,v,l,t,r,b,r,b)=LinPorts.resizeLCursor);
 ASSERT(Mechanisms.SelBorderCursor(root,NIL,l,t,r,b,r,b)=Mechanisms.inside);
 v.fixed:=TRUE;
 ASSERT(Mechanisms.FocusBorderCursor(root,v,l,t,r,b,l-s,t-s)=Mechanisms.inside);
 v.fixed:=FALSE; c.SetOpts({Containers.noCaret});
 ASSERT(Mechanisms.FocusBorderCursor(root,v,l,t,r,b,l-s,t-s)=Mechanisms.inside);
 Kernel.Collect;
 c.SetOpts({});
 ASSERT(Mechanisms.FocusBorderCursor(root,v,l,t,r,b,r,t-s)=LinPorts.resizeRCursor);
 Log.String("Original LinMechanisms: focus and selection cursor geometry, fixed views and GC OK"); Log.Ln
END Run;
END NativeLinMechanisms.
