MODULE Model;
	TYPE Data* = EXTENSIBLE RECORD
		marker: LONGINT; value*: INTEGER; hidden: LONGINT
	END;
	Ref* = POINTER TO Data;
	VAR shared*: Data; count*: INTEGER;
	PROCEDURE Set* (VAR item: Data; value: INTEGER);
	BEGIN item.value := value; item.hidden := 55
	END Set;
	PROCEDURE Check* (IN item: Data): BOOLEAN;
	BEGIN RETURN item.hidden = 55
	END Check;
	PROCEDURE (p: Ref) Value* (): INTEGER, NEW, EXTENSIBLE;
	BEGIN RETURN p.value END Value;
	PROCEDURE Virtual* (p: Ref): INTEGER;
	BEGIN RETURN p.Value() END Virtual;
	PROCEDURE (VAR p: Data) Code* (): INTEGER, NEW, EXTENSIBLE;
	BEGIN RETURN p.value END Code;
	PROCEDURE DynamicCode* (VAR p: Data): INTEGER;
	BEGIN RETURN p.Code() END DynamicCode;
END Model.
