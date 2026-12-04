MODULE NativeCastReject;
IMPORT SYSTEM;
TYPE Word = ARRAY 4 OF BYTE;
VAR a: Word;
PROCEDURE Bad* (x: REAL);
BEGIN a:=SYSTEM.VAL(Word,x) END Bad;
END NativeCastReject.
