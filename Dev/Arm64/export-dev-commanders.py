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
    (out / dst).write_text(s)
