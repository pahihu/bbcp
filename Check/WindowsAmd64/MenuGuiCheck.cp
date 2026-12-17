MODULE WinMenuGuiCheck;
    (* Non-MDI GUI regression. Compile with the Windows x64 compiler and
       invoke WinMenuGuiCheck.Run from a Commander in an ordinary document. *)
    IMPORT Kernel, Models, Views, StdDocuments, StdWindows, WinApi, WinPorts, StdLog;

    PROCEDURE Overlay (ctx: Models.Context): Views.View;
        VAR p: StdDocuments.OverlayProposal;
    BEGIN
        p.op := StdDocuments.poll; ctx.Consider(p); RETURN p.view
    END Overlay;

    PROCEDURE AltLetter (wnd: WinApi.HWND; key, scan: INTEGER);
        VAR ignored: WinApi.LRESULT; flags: LONGINT;
    BEGIN
        flags := LONG(scan) * 10000H + 20000001H;
        ignored := WinApi.SendMessageW(wnd, WinApi.WM_SYSKEYDOWN, WinApi.VK_MENU, 00380001H);
        ignored := WinApi.SendMessageW(wnd, WinApi.WM_SYSKEYDOWN, key, flags);
        (* The real TranslateMessage posts the corresponding WM_SYSCHAR. *)
        ignored := WinApi.SendMessageW(wnd, WinApi.WM_SYSCHAR, key + 32, flags);
        ignored := WinApi.SendMessageW(wnd, WinApi.WM_SYSKEYUP, key, flags + 0C0000000L);
        ignored := WinApi.SendMessageW(wnd, WinApi.WM_SYSKEYUP, WinApi.VK_MENU, 0C0380001L)
    END AltLetter;

    PROCEDURE Run*;
        VAR w: StdWindows.Window; ctx: Models.Context; wnd: WinApi.HWND;
            prev, v: Views.View; ignored: WinApi.LRESULT;
            n, j, count: INTEGER; keys, scans: ARRAY 5 OF INTEGER;
    BEGIN
        w := StdWindows.front; ASSERT(w # NIL, 100);
        ASSERT(w.port IS WinPorts.Port, 101);
        wnd := w.port(WinPorts.Port).wnd; ASSERT(wnd # 0, 102);
        ctx := w.doc.ThisView().context; ASSERT(ctx # NIL, 103);
        keys[0] := ORD("H"); scans[0] := 23H;
        keys[1] := ORD("F"); scans[1] := 21H;
        keys[2] := ORD("E"); scans[2] := 12H;
        keys[3] := ORD("I"); scans[3] := 17H;
        keys[4] := ORD("D"); scans[4] := 20H;
        count := Kernel.trapCount;
        FOR n := 0 TO 19 DO
            prev := NIL;
            FOR j := 0 TO 4 DO
                AltLetter(wnd, keys[j], scans[j]); v := Overlay(ctx);
                ASSERT(v # NIL, 104); ASSERT(v # prev, 105);
                ASSERT(Kernel.trapCount = count, 106); prev := v
            END;
            AltLetter(wnd, ORD("F"), 21H); v := Overlay(ctx); ASSERT(v # NIL, 107);
            ignored := WinApi.SendMessageW(wnd, WinApi.WM_CHAR, ORD("~"), 1);
            ASSERT(Overlay(ctx) = v, 108);
            ASSERT(Kernel.trapCount = count, 109);
            ignored := WinApi.SendMessageW(wnd, WinApi.WM_KEYDOWN, WinApi.VK_ESCAPE, 10001H);
            ASSERT(Overlay(ctx) = NIL, 110)
        END;
        StdLog.String("Windows x64 repeated menu navigation passed"); StdLog.Ln
    END Run;
END WinMenuGuiCheck.
