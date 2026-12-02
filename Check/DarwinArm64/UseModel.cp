MODULE UseModel;
	IMPORT Model;
	TYPE Derived = RECORD (Model.Data) tag: INTEGER END;
	Child = POINTER TO Derived;
	PROCEDURE (p: Child) Value* (): INTEGER;
	BEGIN RETURN p.Value^() + p.tag END Value;
	PROCEDURE (VAR p: Derived) Code* (): INTEGER;
	BEGIN RETURN p.Code^() + 1 END Code;
	PROCEDURE Main* (): INTEGER;
		VAR x: Model.Data; y: Derived; p: Model.Ref; d: Child;
	BEGIN
		Model.Set(Model.shared, 37); Model.Set(x, Model.shared.value);
		ASSERT(Model.Check(x));
		ASSERT(~(p IS Child));
		NEW(d); Model.Set(d^, 42); p := d;
		ASSERT(p IS Child);
		p(Child).tag := 2;
		WITH p: Child DO ASSERT(p.tag = 2) ELSE HALT(12) END;
		ASSERT(Model.Check(p^)); ASSERT(Model.Virtual(p) = 44); ASSERT(Model.DynamicCode(p^) = 43);
		Model.Set(y, x.value); ASSERT(Model.Check(y));
		Model.count := y.value; RETURN Model.count
	END Main;
END UseModel.
