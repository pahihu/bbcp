#!/usr/bin/env python3
"""Check the original Kernel trap report against the actual source offsets."""

import re
import sys
from pathlib import Path

source = Path(sys.argv[1]).read_text()
report = Path(sys.argv[2]).read_text()
expected = [
    ("Leaf", source.index("HALT(77)")),
    ("Middle", source.index(" Leaf\n", source.index("PROCEDURE Middle")) + 1),
    ("Entry", source.index(" Middle\n", source.index("PROCEDURE Entry")) + 1),
]
frames = re.findall(r"^\s*(\d+): NativeTrapStack\.(\w+)\s+\[@=\s*(\d+)\]", report, re.M)
actual = [(int(depth), name, int(offset)) for depth, name, offset in frames[:3]]
expected = [(depth, name, offset) for depth, (name, offset) in enumerate(expected)]
if "Trap stack: recovered from HALT(77)" not in report or not re.search(
    r"^77 \(postcondition violated\)$", report, re.M
):
    sys.exit("Expected the HALT(77) trap report and successful command recovery")
# The current bridge suppresses both stale pointers after siglongjmp.
# Distinguish that known limitation from a present but incorrect stack trace.
if not actual and re.search(r"FP=0+, SP=0+>", report) and not re.search(r"^\s*0:", report, re.M):
    print("Trap stack unavailable: the runtime reported zero frame and stack pointers", file=sys.stderr)
    sys.exit(3)
if actual != expected:
    sys.exit(f"Trap stack mismatch: expected {expected}, got {actual}")
if "stack walk truncated" in report:
    sys.exit("Trap walk did not terminate normally")
print("Trap stack: three frames and exact source offsets OK")
