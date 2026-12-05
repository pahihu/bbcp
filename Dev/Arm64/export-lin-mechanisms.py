#!/usr/bin/env python3
"""Export the original Linux GTK2 mechanism hook for native ARM64."""
from pathlib import Path
from runpy import run_path
import sys
read = run_path(str(Path(__file__).with_name("export-foundation.py")))["read"]
repo = Path(__file__).resolve().parents[2]
source = read(repo / "Lin/Mod/Mechanisms.odc").replace("\ufffc", "")
end = "END LinMechanisms."
assert source.count(end) == 1
(Path(sys.argv[1]) / "LinMechanisms.cp").write_text(source[:source.index(end)+len(end)]+"\n", encoding="utf-8")
