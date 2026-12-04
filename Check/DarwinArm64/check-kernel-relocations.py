"""Compatibility entry point for the bootstrap linker audit."""
from pathlib import Path
import runpy

runpy.run_path(str(Path(__file__).resolve().parents[2] / "Dev/Arm64/link-bootstrap.py"),
               run_name="__main__")
