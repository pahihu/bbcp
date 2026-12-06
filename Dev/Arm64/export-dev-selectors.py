#!/usr/bin/env python3
"""Export the original source selector views."""
from pathlib import Path
from runpy import run_path
import sys
repo = Path(__file__).resolve().parents[2]
read = run_path(str(Path(__file__).with_name("export-foundation.py")))["read"]
s = read(repo / "Dev/Mod/Selectors.odc")
assert s.rstrip().endswith("END DevSelectors.")
(Path(sys.argv[1]) / "DevSelectors.cp").write_text(s)
