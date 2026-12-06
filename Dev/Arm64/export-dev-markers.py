#!/usr/bin/env python3
"""Export the original compiler diagnostic views and resource."""
from pathlib import Path
from runpy import run_path
import shutil
import sys
repo = Path(__file__).resolve().parents[2]
out = Path(sys.argv[1])
read = run_path(str(Path(__file__).with_name("export-foundation.py")))["read"]
s = read(repo / "Dev/Mod/Markers.odc")
assert s.rstrip().endswith("END DevMarkers.")
s = s.replace("tc := NIL; w := Windows.dir.First();", "tc := NIL; IF Windows.dir = NIL THEN RETURN NIL END; w := Windows.dir.First();")
s = s.replace("c := tv.ThisController();", "IF tv = NIL THEN RETURN END;\n\t\tc := tv.ThisController();")
# Do not accidentally toggle a marker in a different focused document.
s = s.replace("VAR v1: Views.View; pos: INTEGER;", "VAR v1: Views.View; pos: INTEGER; tc: TextControllers.Controller;")
s = s.replace("\t\t\tToggleCurrent\n", "\t\t\ttc := TextControllers.Focus();\n\t\t\tIF (tc # NIL) & (tc.text = text) THEN ToggleCurrent END\n")
(out / "DevMarkers.cp").write_text(s)
resource = out / "Dev/Rsrc"
resource.mkdir(parents=True, exist_ok=True)
shutil.copyfile(repo / "Dev/Rsrc/Errors.odc", resource / "Errors.odc")
