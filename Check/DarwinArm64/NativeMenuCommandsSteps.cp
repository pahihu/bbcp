MODULE NativeMenuCommandsSteps;
(* Helper for NativeMenuCommands, loaded after LinInit has installed the fonts:
   replaces the text of the focused document and selects all of it. *)
IMPORT TextModels, TextControllers;

PROCEDURE SetText* (IN s: ARRAY OF CHAR);
  VAR c: TextControllers.Controller; w: TextModels.Writer; i: INTEGER;
BEGIN
  c := TextControllers.Focus();
  ASSERT(c # NIL, 100);
  c.text.Delete(0, c.text.Length());
  w := c.text.NewWriter(NIL); w.SetPos(0); i := 0;
  WHILE s[i] # 0X DO w.WriteChar(s[i]); INC(i) END;
  c.SetSelection(0, c.text.Length())
END SetText;
END NativeMenuCommandsSteps.
