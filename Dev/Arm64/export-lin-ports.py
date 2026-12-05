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
# Permit the same drawing routines to target a same-depth GdkPixmap.
# The caller owns the pixmap and must detach it before releasing it.
# NIL preserves the original GtkDrawingArea window path.
replace("fixed-: Gtk.GtkFixed;", "target: Gdk.GdkDrawable;\n\t\t\tfixed-: Gtk.GtkFixed;")
replace("\tPROCEDURE (p: Port) OpenBuffer*", """    PROCEDURE (p: Port) SetDrawable* (t: Gdk.GdkDrawable), NEW;
    BEGIN p.target := t END SetDrawable;

    PROCEDURE (p: Port) Drawable* (): Gdk.GdkDrawable, NEW;
    BEGIN
        IF p.target # NIL THEN RETURN p.target END;
        RETURN p.da.window
    END Drawable;

\tPROCEDURE (p: Port) OpenBuffer*""")
replace("Gdk.gdk_window_begin_paint_rect(p.da.window, SYSTEM.ADR(rect))",
        "IF p.target = NIL THEN Gdk.gdk_window_begin_paint_rect(p.da.window, SYSTEM.ADR(rect)) END")
replace("Gdk.gdk_window_end_paint(p.da.window)",
        "IF p.target = NIL THEN Gdk.gdk_window_end_paint(p.da.window) END")
replace("map := rd.port.da.window;", "map := rd.port.Drawable();", 2)
replace("Gdk.gdk_cairo_create(rd.port.da.window)", "Gdk.gdk_cairo_create(rd.port.Drawable())")
replace("Gdk.gdk_gc_new(p.da.window)", "Gdk.gdk_gc_new(p.Drawable())")
replace("Gdk.gdk_pixmap_new(p.da.window,", "Gdk.gdk_pixmap_new(p.Drawable(),")
replace("rd.map, rd.gc, p.da.window,", "rd.map, rd.gc, p.Drawable(),")
replace("PROCEDURE (rd: Rider) RestoreRect* (l, t, r, b: INTEGER; dispose: BOOLEAN);",
        "PROCEDURE (rd: Rider) RestoreRect* (l, t, r, b: INTEGER; dispose: BOOLEAN); VAR restoreGC: Gdk.GdkGC;")
replace("Gdk.gdk_draw_drawable(rd.port.da.window, rd.port.da.style.white_gc,",
        "IF rd.port.target = NIL THEN restoreGC := rd.port.da.style.white_gc ELSE restoreGC := rd.gc END;\n        Gdk.gdk_draw_drawable(rd.port.Drawable(), restoreGC,")
replace("Gdk.gdk_gc_new(rd.port.da.window)", "Gdk.gdk_gc_new(rd.port.Drawable())")
replace("Gdk.gdk_draw_drawable(rd.port.da.window, gc,\n\t\t\trd.port.da.window,",
        "Gdk.gdk_draw_drawable(rd.port.Drawable(), gc,\n\t\t\trd.port.Drawable(),")
# Window invalidation remains a window-only operation.
replace("(* Invalidate the new area *)", "(* Invalidate the new area *)\n        IF rd.port.target = NIL THEN")
replace("(* pattern origin correction *)", "END;\n\t\t(* pattern origin correction *)")

if len(sys.argv) == 3:
    # Test only: no widget or cursor creation. Test pure rider operations.
    replace("BEGIN\n\tInit\nEND LinPorts.", "END LinPorts.")
(out / "LinPorts.cp").write_text(source, encoding="utf-8")
