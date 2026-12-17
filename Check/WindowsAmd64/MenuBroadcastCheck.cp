MODULE StdMenuBroadcastCheck;
    IMPORT Views, Stores, StdLog;

    TYPE
        TestView = POINTER TO RECORD (Views.View) END;
        TestHook = POINTER TO RECORD (Views.MsgHook)
            seen: INTEGER
        END;
        TestMessage = RECORD (Views.Message) value: INTEGER END;

    PROCEDURE (v: TestView) Restore (f: Views.Frame; l, t, r, b: INTEGER);
    BEGIN
    END Restore;

    PROCEDURE (h: TestHook) RestoreDomain (domain: Stores.Domain);
    BEGIN
    END RestoreDomain;

    PROCEDURE (h: TestHook) Omnicast (VAR msg: ANYREC);
    BEGIN
        WITH msg: TestMessage DO
            ASSERT(msg.view = NIL, 100);
            ASSERT(msg.value = h.seen + 1, 101);
            INC(h.seen)
        ELSE HALT(102)
        END
    END Omnicast;

    PROCEDURE Local (v: TestView; prime: BOOLEAN; i: INTEGER);
        VAR msg: TestMessage;
    BEGIN
        msg.value := i;
        IF prime THEN Views.Broadcast(v, msg)
        ELSE Views.Omnicast(msg)
        END
    END Local;

    PROCEDURE RunLocal*;
        VAR v: TestView; h: TestHook; i: INTEGER;
    BEGIN
        NEW(v); NEW(h); Views.SetMsgHook(h);
        FOR i := 1 TO 1000 DO
            (* Separate calls reuse the stack frame. In the second call,
               msg is a fresh local record with an unassigned view field,
               exactly like DropMenuMsg in StdMenus.DropMenu. *)
            Local(v, TRUE, i); Local(v, FALSE, i)
        END;
        ASSERT(h.seen = 1000, 105);
        StdLog.String("Fresh local broadcast regression passed"); StdLog.Ln
    END RunLocal;

    PROCEDURE Run*;
        VAR v: TestView; h: TestHook; msg: TestMessage; i: INTEGER;
    BEGIN
        NEW(v); NEW(h); Views.SetMsgHook(h);
        FOR i := 1 TO 1000 DO
            msg.value := i;
            (* Broadcast sets the message's target, even without a domain. *)
            Views.Broadcast(v, msg);
            ASSERT(msg.view = v, 103);
            Views.Omnicast(msg)
        END;
        ASSERT(h.seen = 1000, 104);
        StdLog.String("Omnicast target regression passed"); StdLog.Ln
    END Run;
END StdMenuBroadcastCheck.
