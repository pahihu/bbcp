MODULE NativeO7Build;
IMPORT V:=DevCPVarm64;
PROCEDURE Run*;
BEGIN
 ASSERT(V.CompileOCFOptions("O7Files.cp",V.editorOptions));
 ASSERT(V.CompileOCFOptions("O7Texts.cp",V.editorOptions));
 ASSERT(V.CompileOCFOptions("O7Oberon.cp",V.editorOptions));
 ASSERT(V.CompileOCFOptions("O7S.cp",V.editorOptions));
 ASSERT(V.CompileOCFOptions("O7B.cp",V.editorOptions));
 ASSERT(V.CompileOCFOptions("O7ARMv6M.cp",V.editorOptions));
 ASSERT(V.CompileOCFOptions("O7ARMv6MG.cp",V.editorOptions));
 ASSERT(V.CompileOCFOptions("O7ARMv6MP.cp",V.editorOptions))
END Run;
END NativeO7Build.
