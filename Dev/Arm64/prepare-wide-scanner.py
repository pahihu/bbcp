#!/usr/bin/env python3
"""Make the scanner's legacy byte shadow explicit on checked ARM64."""
from pathlib import Path
import sys

def fix(source):
    old = "str^ := SHORT(lstr$)\n\t\t\tELSE"
    new = """(* NewString uses lstr for wide literals. Preserve the
                   legacy low-byte shadow without checked CHAR narrowing. *)
                i := 0;
                WHILE i < intval DO
                    str[i] := SHORT(CHR(ORD(lstr[i]) MOD 256)); INC(i)
                END
            ELSE"""
    if old in source:
        assert source.count(old) == 1
        return source.replace(old, new)
    assert new in source, "Unrecognized scanner"
    return source

if __name__ == "__main__":
    path = Path(sys.argv[1])
    path.write_text(fix(path.read_text()))
