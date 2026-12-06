#!/usr/bin/env python3
"""Extend prepared native CPM with a UTF-16 editor source and diagnostic API."""
from pathlib import Path
import sys

def prepare(s):
    if "PROCEDURE InitText*" in s:
        return s
    anchor = "    PROCEDURE Close*;"
    assert s.count(anchor) == 1
    return s.replace(anchor, """    PROCEDURE InitText* (IN source: ARRAY OF CHAR; n: INTEGER);
        VAR i: INTEGER;
    BEGIN
        ASSERT((n>=0)&(n<1000000H)&(n<=LEN(source)));
        NEW(in,n+1);
        noerr:=TRUE; options:={}; curpos:=0; errpos:=0; lastpos:=-11; errors:=0;
        FOR i:=0 TO n-1 DO
            IF source[i]=0X THEN Mark(3,i) END;
            in[i]:=source[i]
        END;
        in[n]:=0X
    END InitText;

    PROCEDURE Diagnostic* (index: INTEGER; OUT number,pos: INTEGER): BOOLEAN;
    BEGIN
        IF (index<0) OR (index>=MIN(errors,maxErrors)) THEN
            number:=0; pos:=0; RETURN FALSE
        END;
        number:=errNo[index]; pos:=errPos[index]; RETURN TRUE
    END Diagnostic;

""" + anchor).replace("PROCEDURE^ err* (n: INTEGER);", "PROCEDURE^ err* (n: INTEGER);\n    PROCEDURE^ Mark* (n,pos: INTEGER);")

if __name__ == "__main__":
    p = Path(sys.argv[1])
    p.write_text(prepare(p.read_text()))
