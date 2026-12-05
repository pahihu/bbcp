#!/usr/bin/env python3
"""Make Kernel.Identifier's descriptor address LP64-safe in a source export."""
from pathlib import Path
import sys

def prepare(source):
    old = "Identifier* = ABSTRACT RECORD\n\t\t\ttyp*: INTEGER;"
    new = "Identifier* = ABSTRACT RECORD\n\t\t\ttyp*: S.ADDRESS;"
    if source.count(old) == 1:
        return source.replace(old, new)
    assert source.count(new) == 1, "unexpected Kernel.Identifier declaration"
    return source

if __name__ == "__main__":
    path = Path(sys.argv[1])
    path.write_text(prepare(path.read_text()))
