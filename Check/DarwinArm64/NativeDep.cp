MODULE NativeDep;
VAR count*, finalized*, closed*: INTEGER;
PROCEDURE Add*(x: INTEGER): INTEGER;
BEGIN RETURN x+count END Add;
BEGIN count:=20
END NativeDep.
