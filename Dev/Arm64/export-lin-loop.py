#!/usr/bin/env python3
"""Export the original platform-independent BlackBox event loop."""
from pathlib import Path
from runpy import run_path
import sys
read = run_path(str(Path(__file__).with_name("export-foundation.py")))["read"]
repo = Path(__file__).resolve().parents[2]
source = read(repo / "System/Mod/Loop.odc").replace("\ufffc", "")
end = "END Loop."
assert source.count(end) == 1
(Path(sys.argv[1]) / "Loop.cp").write_text(source[:source.index(end)+len(end)]+"\n", encoding="utf-8")
