#!/usr/bin/env python3
"""Write a test copy of the original Paket/Mod/Http.odc whose fixed port 80 is
replaced by the exported variable testPort, so the original download code can
talk to an in-process server on an unprivileged loopback port. Never installed
in the application. Usage: export-paket-test.py OUTPUT.cp"""
import sys
from pathlib import Path
from runpy import run_path
repo = Path(__file__).resolve().parents[2]
read = run_path(str(repo / "Dev/Arm64/export-foundation.py"))["read"]
t = read(repo / "Paket/Mod/Http.odc").replace("￼", "")
for old, new in (("\t\tfont*: Fonts.Font;", "\t\tfont*: Fonts.Font; testPort*: ARRAY 8 OF CHAR;"),
                 ('s.address := host$ + ":80";', 's.address := host$ + ":" + testPort;')):
    if t.count(old) != 1:
        sys.exit(f"adaptation text not found exactly once: {old!r}")
    t = t.replace(old, new)
Path(sys.argv[1]).write_text(t, encoding="utf-8")
