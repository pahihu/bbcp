#!/usr/bin/env python3
"""Export the original GdkPixbuf/GIO interface for native LP64."""
from pathlib import Path
from runpy import run_path
import sys

read = run_path(str(Path(__file__).with_name("export-foundation.py")))["read"]
repo = Path(__file__).resolve().parents[2]
out = Path(sys.argv[1])
s = read(repo / "Lin/Mod/GdkPixbuf.odc").replace("\ufffc", "")
s = s[:s.index("END LinGdkPixbuf.")+len("END LinGdkPixbuf.")] + "\n"
s = s.replace('["libgdk_pixbuf-2.0.so.0"]', '["gdkpixbuf"]')
# Raw pointers: no Component Pascal array descriptors or CP callbacks.
s = s.replace("IN data: ARRAY [untagged] OF BYTE", "data: SYSTEM.ADDRESS")
s = s.replace("PROCEDURE (user_data: SYSTEM.PTR)", "PROCEDURE [ccall] (user_data: SYSTEM.ADDRESS)")
s = s.replace("user_data: SYSTEM.PTR", "user_data: SYSTEM.ADDRESS")
s = s.replace("VAR error: Glib.GError", "error: SYSTEM.ADDRESS")
s = s.replace("END LinGdkPixbuf.", """PROCEDURE [ccall] get_rowstride* ["gdk_pixbuf_get_rowstride"] (pixbuf: Gdk.GdkPixbuf): INTEGER;
END LinGdkPixbuf.""")
(out / "LinGdkPixbuf.cp").write_text(s, encoding="utf-8")
