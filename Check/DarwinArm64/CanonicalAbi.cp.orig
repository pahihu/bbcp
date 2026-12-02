MODULE CanonicalAbi;
	IMPORT SYSTEM, Model;
	TYPE Data = RECORD (Model.Data)
		extra: ARRAY 2 OF Model.Ref
	END; Child = POINTER TO Data;
	Ints = POINTER TO ARRAY OF INTEGER;
	Refs = ARRAY 2 OF Model.Ref;
	Fixed = POINTER TO Refs;
	VAR global: Child; (* represented in Module.ptrs *)

	PROCEDURE Main* (): INTEGER;
		VAR p: Child; base: Model.Ref; a: Ints; f: Fixed; tag, baseTag, owner, names, adr, method, first, last, ptrs, varBase: LONGINT;
			n, id, off0, off1, off2, off3, off4: INTEGER; ch: SHORTCHAR;
	BEGIN
		NEW(p); NEW(base);
		adr := SYSTEM.ADR(p^);
		ASSERT(adr MOD 16 = 0);
		SYSTEM.GET(adr - 8, tag);
		SYSTEM.GET(SYSTEM.ADR(base^) - 8, baseTag);
		ASSERT((tag MOD 4 = 0) & (baseTag MOD 4 = 0));
		SYSTEM.GET(tag, n); ASSERT(n = SIZE(Data));
		SYSTEM.GET(tag + 16, id); ASSERT(id DIV 16 MOD 16 = 1);
		SYSTEM.GET(tag + 24, method); ASSERT(method = baseTag);
		SYSTEM.GET(tag + 32, method); ASSERT(method = tag);
		SYSTEM.GET(tag - 8, method); ASSERT(method = 0); (* reserved FINALIZE *)
		SYSTEM.GET(tag - 16, method); ASSERT(method # 0);
		SYSTEM.GET(tag - 32, method); ASSERT(method = -1); (* end of method table *)
		SYSTEM.GET(tag + 8, owner); ASSERT(owner # 0);
		SYSTEM.GET(owner + 112, names); SYSTEM.GET(names, ch); ASSERT(ch = 0X);
		SYSTEM.GET(owner + 144, ch); ASSERT(ch = "C");
		Model.HiddenOffsets(off0, off1, off2);
		off3 := SHORT(SYSTEM.ADR(p.extra[0]) - adr);
		off4 := SHORT(SYSTEM.ADR(p.extra[1]) - adr);
		SYSTEM.GET(tag + 160, n); ASSERT(n = off0);
		SYSTEM.GET(tag + 164, n); ASSERT(n = off1);
		SYSTEM.GET(tag + 168, n); ASSERT(n = off2);
		SYSTEM.GET(tag + 172, n); ASSERT(n = off3);
		SYSTEM.GET(tag + 176, n); ASSERT(n = off4);
		SYSTEM.GET(tag + 180, n); ASSERT(n = -24);
		SYSTEM.GET(tag + 184, n); ASSERT(n = -1);
		global := p;
		SYSTEM.GET(owner + 52, n); ASSERT(n = 1);
		SYSTEM.GET(owner + 104, varBase); SYSTEM.GET(owner + 120, ptrs);
		SYSTEM.GET(ptrs, n); ASSERT(varBase + n = SYSTEM.ADR(global));
		NEW(a, 3); a[2] := 8;
		adr := SYSTEM.VAL(LONGINT, a); SYSTEM.GET(adr - 8, tag);
		ASSERT(tag MOD 4 = 2); SYSTEM.GET(tag - 2, n); ASSERT(n = 4);
		SYSTEM.GET(adr + 16, first); SYSTEM.GET(adr, last);
		ASSERT((first = adr + 28) & (last = first + 8) & (LEN(a) = 3));
		SYSTEM.GET(last, n); ASSERT(n = 8);
		NEW(f); f[1] := p; adr := SYSTEM.VAL(LONGINT, f);
		SYSTEM.GET(adr - 8, tag); ASSERT(tag MOD 4 = 2);
		SYSTEM.GET(tag - 2 + 160, n); ASSERT(n = 0);
		SYSTEM.GET(tag - 2 + 164, n); ASSERT(n = -8);
		SYSTEM.GET(adr + 16, first); SYSTEM.GET(adr, last);
		ASSERT((first = adr + 24) & (last = first + 8));
		ASSERT(f[1] = p);
		Model.Set(p^, 37); ASSERT(Model.Virtual(p) = 37);
		RETURN Model.DynamicCode(p^)
	END Main;
END CanonicalAbi.
