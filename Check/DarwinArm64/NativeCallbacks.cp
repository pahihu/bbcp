MODULE NativeCallbacks;
TYPE Fn* = PROCEDURE (n: INTEGER): INTEGER;
VAR callback*: Fn;
PROCEDURE Add* (n: INTEGER): INTEGER;
BEGIN RETURN n+2 END Add;
PROCEDURE Invoke* (f: Fn; n: INTEGER): INTEGER;
BEGIN RETURN f(n) END Invoke;
PROCEDURE Select* (): Fn;
BEGIN RETURN callback END Select;
PROCEDURE Set* (VAR f: Fn);
BEGIN f:=Add END Set;
BEGIN callback:=Add
END NativeCallbacks.
