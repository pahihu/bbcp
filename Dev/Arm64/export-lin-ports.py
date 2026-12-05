#!/usr/bin/env python3
"""Export original LinPorts with explicit point-layout conversions."""
from pathlib import Path
from runpy import run_path
import sys

read = run_path(str(Path(__file__).with_name("export-foundation.py")))["read"]
repo = Path(__file__).resolve().parents[2]
if len(sys.argv) not in (2, 3) or (len(sys.argv) == 3 and sys.argv[2] != "--headless-fixture"):
    raise SystemExit("Usage: export-lin-ports.py image [--headless-fixture]")
out = Path(sys.argv[1])
out.mkdir(parents=True, exist_ok=True)
source = read(repo / "Lin/Mod/Ports.odc").replace("\ufffc", "")

def replace(old, new, count=1):
    global source
    assert source.count(old) == count, old
    source = source.replace(old, new)

# The original SYSTEM.VAL of an entire open array is an unsupported
# aggregate cast. Express the same borrow as an explicit data address.
# Both Point types have two INTEGER fields in the same order. The GDK
# procedures take IN points and the count; they do not retain the array.
replace("polyPtr[i] := SYSTEM.VAL(Ports.Point, pap[i]); INC(i)",
        "polyPtr[i].x := pap[i].x; polyPtr[i].y := pap[i].y; INC(i)")
replace("\t\tASSERT(s >= Ports.fill, 23);", """\t\tASSERT(s >= Ports.fill, 23);
        IF (path = Ports.closedPoly) OR (path = Ports.openPoly) THEN
            ASSERT(n >= 2, 20);
            ASSERT(SIZE(Ports.Point) = SIZE(Gdk.GdkPoint));
            pap := SYSTEM.VAL(PAP, SYSTEM.ADR(pts))
        END;""")
replace("SYSTEM.VAL(Gdk.GdkPoints, pts)", "pap", 3)
if len(sys.argv) == 3:
    # Test only: no widget or cursor creation. Test pure rider operations.
    replace("BEGIN\n\tInit\nEND LinPorts.", "END LinPorts.")
(out / "LinPorts.cp").write_text(source, encoding="utf-8")
