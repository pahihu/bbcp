MODULE NativeLifePlugin;
IMPORT State := NativeLifeState;

TYPE Object = POINTER TO RECORD value: INTEGER END;
VAR root: Object;

PROCEDURE (p: Object) FINALIZE-;
BEGIN
 INC(State.finalized);
 State.events := State.events * 10 + p.value
END FINALIZE;

BEGIN
 INC(State.opened);
 NEW(root); root.value := 2
CLOSE
 INC(State.closed);
 State.events := State.events * 10 + 1
END NativeLifePlugin.
