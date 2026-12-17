MODULE WinMenuGuiCheck;
    (* Non-MDI GUI regression. Compile with the Windows x64 compiler and
       invoke WinMenuGuiCheck.Run from a Commander in an ordinary document. *)
    IMPORT Kernel, Models, Views, Services, StdDocuments, StdWindows, WinApi, WinPorts, StdLog;

    CONST sequenceLen = 11; cycles = 20;
    TYPE
        QueuedCheck = POINTER TO RECORD (Services.Action)
            w: StdWindows.Window; ctx: Models.Context; wnd: WinApi.HWND;
            prev: Views.View; step, traps: INTEGER; deadline: LONGINT;
            waiting, finishing: BOOLEAN
        END;
    VAR active: QueuedCheck; sequence: ARRAY sequenceLen + 1 OF CHAR;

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
            n, j, count: INTEGER; keys, scans: ARRAY 7 OF INTEGER;
    BEGIN
        w := StdWindows.front; ASSERT(w # NIL, 100);
        ASSERT(w.port IS WinPorts.Port, 101);
        wnd := w.port(WinPorts.Port).wnd; ASSERT(wnd # 0, 102);
        ctx := w.doc.ThisView().context; ASSERT(ctx # NIL, 103);
        keys[0] := ORD("H"); scans[0] := 23H;
        keys[1] := ORD("F"); scans[1] := 21H;
        keys[2] := ORD("E"); scans[2] := 12H;
        keys[3] := ORD("A"); scans[3] := 1EH;
        keys[4] := ORD("I"); scans[4] := 17H;
        keys[5] := ORD("D"); scans[5] := 20H;
        keys[6] := ORD("T"); scans[6] := 14H;
        count := Kernel.trapCount;
        FOR n := 0 TO 19 DO
            prev := NIL;
            FOR j := 0 TO 6 DO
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

    PROCEDURE PostAltLetter (wnd: WinApi.HWND; key: CHAR);
        VAR scan: INTEGER; flags: LONGINT;
    BEGIN
        scan := WinApi.MapVirtualKeyW(ORD(key), 0);
        flags := LONG(scan) * 10000H + 20000001H;
        ASSERT(WinApi.PostMessageW(wnd, WinApi.WM_SYSKEYDOWN, WinApi.VK_MENU, 00380001H) # 0, 120);
        ASSERT(WinApi.PostMessageW(wnd, WinApi.WM_SYSKEYDOWN, ORD(key), flags) # 0, 121);
        ASSERT(WinApi.PostMessageW(wnd, WinApi.WM_SYSKEYUP, ORD(key), flags + 0C0000000L) # 0, 122);
        ASSERT(WinApi.PostMessageW(wnd, WinApi.WM_SYSKEYUP, WinApi.VK_MENU, 0C0380001L) # 0, 123)
    END PostAltLetter;

    PROCEDURE Fail (a: QueuedCheck; IN why: ARRAY OF CHAR);
    BEGIN
        StdLog.String("Windows queued menu check failed after "); StdLog.Int(a.step);
        StdLog.String(" switches: "); StdLog.String(why); StdLog.Ln;
        IF a.step < cycles * sequenceLen THEN
            StdLog.String("Expected menu: Alt+"); StdLog.Char(sequence[a.step MOD sequenceLen]); StdLog.Ln
        END;
        active := NIL
    END Fail;

    PROCEDURE (a: QueuedCheck) Do;
        VAR v: Views.View; now: LONGINT;
    BEGIN
        IF (a.w # StdWindows.front) OR (a.w.doc = NIL) THEN Fail(a, "focus changed"); RETURN END;
        IF Kernel.trapCount # a.traps THEN Fail(a, "trap"); RETURN END;
        now := Services.Ticks();
        IF a.waiting THEN
            v := Overlay(a.ctx);
            IF a.finishing THEN
                IF v = NIL THEN
                    StdLog.String("Windows queued menu switching passed: 220 switches"); StdLog.Ln;
                    active := NIL; RETURN
                END
            ELSIF (v # NIL) & (v # a.prev) THEN
                a.prev := v; INC(a.step); a.waiting := FALSE
            END;
            IF a.waiting THEN
                IF now >= a.deadline THEN Fail(a, "overlay did not change"); RETURN END;
                Services.DoLater(a, now + 50); RETURN
            END
        END;
        IF a.step = cycles * sequenceLen THEN
            a.finishing := TRUE;
            ASSERT(WinApi.PostMessageW(a.wnd, WinApi.WM_KEYDOWN, WinApi.VK_ESCAPE, 10001H) # 0, 124);
            ASSERT(WinApi.PostMessageW(a.wnd, WinApi.WM_KEYUP, WinApi.VK_ESCAPE, 0C0010001L) # 0, 125)
        ELSE
            PostAltLetter(a.wnd, sequence[a.step MOD sequenceLen])
        END;
        a.waiting := TRUE; a.deadline := now + 2000;
        Services.DoLater(a, now + 50)
    END Do;

    PROCEDURE RunQueued*;
        VAR a: QueuedCheck; w: StdWindows.Window;
    BEGIN
        ASSERT(active = NIL, 126); w := StdWindows.front; ASSERT(w # NIL, 127);
        ASSERT(w.port IS WinPorts.Port, 98); NEW(a); a.w := w;
        a.wnd := w.port(WinPorts.Port).wnd; a.ctx := w.doc.ThisView().context;
        ASSERT((a.wnd # 0) & (a.ctx # NIL), 99);
        a.prev := Overlay(a.ctx); ASSERT(a.prev = NIL, 97); a.traps := Kernel.trapCount;
        sequence := "HFEAIHFEIDT"; active := a; Services.DoLater(a, Services.Ticks() + 100);
        StdLog.String("Queued menu check started; leave focus in BlackBox"); StdLog.Ln
    END RunQueued;
END WinMenuGuiCheck.
