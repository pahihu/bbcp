MODULE NativeSetIn;
(* x IN s is FALSE, never a trap, for x outside 0..MAX(SET). The original
   frameworks depend on it (TextControllers.PrepareToTrack with mode = none).
   INCL/EXCL range traps are covered by NativeLanguageTraps. A LONGINT x is
   narrowed to INTEGER by the frontend first (checked, as in the original). *)
CONST none = -1; a = 1; b = 2; c = 3;
VAR s: SET; k: INTEGER; l: LONGINT;

PROCEDURE InConst (m: INTEGER): BOOLEAN;
BEGIN RETURN m IN {a, b, c} END InConst;

PROCEDURE InVar (m: INTEGER; set: SET): BOOLEAN;
BEGIN RETURN m IN set END InVar;

PROCEDURE InLong (m: LONGINT; set: SET): BOOLEAN;
BEGIN RETURN m IN set END InLong;

PROCEDURE Chain (m: INTEGER; toggle: BOOLEAN): INTEGER;
BEGIN
	(* same shape as PrepareToTrack *)
	IF toggle & (m > 100) THEN RETURN 2
	ELSIF m IN {a, b, c} THEN RETURN 3
	ELSE RETURN 4
	END
END Chain;

PROCEDURE Run*;
BEGIN
	ASSERT(InConst(1)); ASSERT(InConst(3)); ASSERT(~InConst(0)); ASSERT(~InConst(4));
	ASSERT(~InConst(none)); ASSERT(~InConst(32)); ASSERT(~InConst(33)); ASSERT(~InConst(MIN(INTEGER)));
	ASSERT(~InConst(MAX(INTEGER)));
	s := {0, 31};
	ASSERT(InVar(0, s)); ASSERT(InVar(31, s)); ASSERT(~InVar(30, s));
	ASSERT(~InVar(-1, s)); ASSERT(~InVar(32, s)); ASSERT(~InVar(63, s)); ASSERT(~InVar(-32, s));
	s := {0 .. 31};
	ASSERT(~InVar(-1, s)); ASSERT(~InVar(32, s)); ASSERT(~InVar(MIN(INTEGER), s));
	ASSERT(InLong(5, {5})); ASSERT(~InLong(-1, {0 .. 31})); ASSERT(~InLong(32, {0 .. 31}));
	k := none; ASSERT(~(k IN {a, b, c})); ASSERT(Chain(none, FALSE) = 4); ASSERT(Chain(2, FALSE) = 3);
	ASSERT(Chain(200, TRUE) = 2); ASSERT(Chain(none, TRUE) = 4);
	l := 40; ASSERT(~(l IN {0 .. 31}))
END Run;
END NativeSetIn.
