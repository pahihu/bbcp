MODULE DocumentFixture;
	IMPORT Files, Documents, StdTextConv, Stores, TextViews;

	PROCEDURE Write*;
		VAR loc: Files.Locator; f, out: Files.File; doc: Stores.Store; res: INTEGER;
	BEGIN
		loc := Files.dir.This("");
		f := Files.dir.Old(loc, "Sample.txt", Files.shared);
		ASSERT(f # NIL);
		StdTextConv.ImportUtf8(f, doc);
		out := Files.dir.New(loc, Files.dontAsk);
		ASSERT(out # NIL);
		Documents.ExportDocument(doc, out);
		out.Register("Sample", "odc", Files.dontAsk, res);
		ASSERT(res = 0);
		out.Close; f.Close
	END Write;

	PROCEDURE Read*;
		VAR loc: Files.Locator; f, out: Files.File; doc: Stores.Store; res: INTEGER;
	BEGIN
		loc := Files.dir.This("");
		f := Files.dir.Old(loc, "Edited.odc", Files.shared);
		ASSERT(f # NIL);
		Documents.ImportDocument(f, doc);
		ASSERT(doc IS TextViews.View);
		out := Files.dir.New(loc, Files.dontAsk);
		ASSERT(out # NIL);
		StdTextConv.ExportUtf8(doc(TextViews.View), out);
		out.Register("Edited", "txt", Files.dontAsk, res);
		ASSERT(res = 0);
		out.Close; f.Close
	END Read;
END DocumentFixture.
