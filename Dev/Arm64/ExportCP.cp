MODULE DevExportCP;
IMPORT Files, Documents, Stores, StdTextConv, StdLog;
PROCEDURE Run*;
VAR loc: Files.Locator; f,g: Files.File; s: Stores.Store; res: INTEGER;
BEGIN
 loc:=Files.dir.This(""); f:=Files.dir.Old(loc,"Input.odc",TRUE);
 ASSERT(f#NIL); Documents.ImportDocument(f,s);
 g:=Files.dir.New(loc,Files.dontAsk); ASSERT(g#NIL);
 StdTextConv.ExportUtf8(s,g); g.Register("Output","cp",Files.dontAsk,res); g.Close; ASSERT(res=0)
END Run;
END DevExportCP.
