MODULE NativeTextClickSteps;
(* Helper for NativeTextClick: dumps window text and clicks inside the document. *)
IMPORT SYSTEM, Kernel, Dialog, Windows, Views, Documents, TextViews, TextModels, Console, LinConsole, StdWindows;

PROCEDURE Say (IN s: ARRAY OF CHAR);
BEGIN Console.WriteStr(s); Console.WriteLn END Say;

PROCEDURE Dump*;
  VAR w: Windows.Window; v: Views.View; m: TextModels.Model; r: TextModels.Reader; ch: CHAR; n: INTEGER;
BEGIN
  w := Windows.dir.First();
  WHILE w # NIL DO
    Say("-- window");
    v := w.doc.ThisView();
    IF v IS TextViews.View THEN
      m := v(TextViews.View).ThisModel(); r := m.NewReader(NIL); r.SetPos(0); n := 0;
      Console.WriteStr("   text[");
      r.ReadChar(ch);
      WHILE ~r.eot & (n < 4000) DO
        IF ch = 0DX THEN Console.WriteChar(0AX) ELSIF ch >= 20X THEN Console.WriteChar(ch) ELSIF ch = 9X THEN Console.WriteChar(" ") END;
        r.ReadChar(ch); INC(n)
      END;
      Console.WriteStr("]"); Console.WriteLn
    END;
    w := Windows.dir.Next(w)
  END
END Dump;

PROCEDURE DocWindow (): Windows.Window;
  VAR w: Windows.Window; v: Views.View;
BEGIN
  w := Windows.dir.First();
  WHILE w # NIL DO
    v := w.doc.ThisView();
    IF (v IS TextViews.View) & (v(TextViews.View).ThisModel().Length() > 0) THEN RETURN w END;
    w := Windows.dir.Next(w)
  END;
  RETURN NIL
END DocWindow;

PROCEDURE ClickBody (a, b, c: SYSTEM.ADDRESS);
  VAR w: Windows.Window;
BEGIN
  w := DocWindow();
  IF w = NIL THEN Say("no doc window") ELSE
    Say("clicking"); StdWindows.Track(w(StdWindows.Window), 120, 60, {16}); Say("click returned")
  END
END ClickBody;

PROCEDURE Click*;
BEGIN
  Kernel.Try(ClickBody, 0, 0, 0);
  Say("after Try")
END Click;
END NativeTextClickSteps.
