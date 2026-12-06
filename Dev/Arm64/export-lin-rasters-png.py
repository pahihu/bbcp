#!/usr/bin/env python3
"""Export the original GdkPixbuf-backed PNG raster directory."""
from pathlib import Path
from runpy import run_path
import sys

read = run_path(str(Path(__file__).with_name("export-foundation.py")))["read"]
repo = Path(__file__).resolve().parents[2]
s = read(repo / "Lin/Mod/RastersPng.odc").replace("\ufffc", "")
def replace(old, new):
    global s
    assert s.count(old) == 1, old
    s = s.replace(old, new)

replace("Pixbufs.g_bytes_new(r.bytes, len)", "Pixbufs.g_bytes_new(SYSTEM.ADR(r.bytes[0]), len)")
replace("Pixbufs.new_from_stream(stream, NIL, error)", "Pixbufs.new_from_stream(stream, NIL, SYSTEM.ADR(error))")
# Dispose is only called by Raster.FINALIZE; retain the typed receiver.
replace("Dispose (r: SYSTEM.PTR)", "Dispose (r: Raster)")
replace("WITH r: Raster DO", "")
replace("UNTIL p = NIL\n\t\tEND", "UNTIL p = NIL")
# DPI metadata is an ASCII decimal string. Do not construct a tagged CP
# array descriptor over foreign storage.
start = s.index("\tPROCEDURE ThisDpi")
end = s.index("END ThisDpi;", start)+len("END ThisDpi;")
s = s[:start]+"""    PROCEDURE ThisDpi (p: Gdk.GdkPixbuf; x: BOOLEAN): INTEGER;
        VAR a: Pixbufs.PString; dpi, i, d: INTEGER;
    BEGIN
        IF x THEN a := Pixbufs.get_option(p, "x-dpi")
        ELSE a := Pixbufs.get_option(p, "y-dpi") END;
        dpi := 0; i := 0;
        IF a # NIL THEN
            WHILE (i < 9) & (a[i] >= "0") & (a[i] <= "9") DO
                d := ORD(a[i])-ORD("0"); dpi := dpi*10+d; INC(i)
            END;
            IF a[i] # 0X THEN dpi := 0 END
        END;
        IF dpi <= 0 THEN dpi := defDPI END;
        RETURN dpi
    END ThisDpi;"""+s[end:]
# The screen rider already exposes the actual drawable (window or pixmap).
replace("rd.port.da.window", "rd.port.Drawable()")
# Cache overflow returns a newly owned pixbuf; release it after painting.
replace("u: INTEGER): Gdk.GdkPixbuf;", "u: INTEGER; OUT temporary: BOOLEAN): Gdk.GdkPixbuf;")
replace("portppi := Ports.inch DIV u;", "temporary := FALSE; portppi := Ports.inch DIV u;")
replace("IF i < cap THEN r.scaled[i].pixbuf := res; r.scaled[i].unit := u END",
        "IF i < cap THEN r.scaled[i].pixbuf := res; r.scaled[i].unit := u ELSE temporary := TRUE END")
replace("rd: LinPorts.Rider;", "rd: LinPorts.Rider; temporary: BOOLEAN;")
replace("ThisUnitPixbuf(r, rd.Base().unit)", "ThisUnitPixbuf(r, rd.Base().unit, temporary)")
replace("Gdk.cairo_destroy(cr)", "Gdk.cairo_destroy(cr); IF temporary THEN GObject.g_object_unref(p) END")
# Avoid zero-sized pixbufs at coarse resolutions.
replace("w := r.pwid * Ports.inch DIV r.xppi DIV u;", "w := MAX(1, r.pwid * Ports.inch DIV r.xppi DIV u);")
replace("h := r.phei * Ports.inch DIV r.yppi DIV u;", "h := MAX(1, r.phei * Ports.inch DIV r.yppi DIV u);")
(Path(sys.argv[1]) / "LinRastersPng.cp").write_text(s, encoding="utf-8")
