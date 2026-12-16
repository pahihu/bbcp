#!/usr/bin/env python3
"""Prepare original Controls and DevCommanders sources."""
from pathlib import Path
from runpy import run_path
import sys
repo = Path(__file__).resolve().parents[2]
out = Path(sys.argv[1])
read = run_path(str(Path(__file__).with_name("export-foundation.py")))["read"]
for src, dst in [("System/Mod/Controls.odc","Controls.cp"), ("Dev/Mod/Commanders.odc","DevCommanders.cp")]:
    s = read(repo / src)
    if dst == "Controls.cp":
        # The default range of an INTEGER up-down field is MIN(INTEGER)..MAX; the
        # original computes -c.min, which wraps to MIN(INTEGER) there and is then
        # replaced by c.max. Keep that result without a wrapping negation.
        old = "\t\t\tm := -c.min;\n"
        assert s.count(old) == 1
        s = s.replace(old, "\t\t\tIF c.min = MIN(INTEGER) THEN m := MIN(INTEGER) ELSE m := -c.min END;\n")
    (out / dst).write_text(s)
