#!/usr/bin/env python3
"""Export the original LinFonts with narrow source-level string adapters."""
from pathlib import Path
from runpy import run_path
import sys

read = run_path(str(Path(__file__).with_name("export-foundation.py")))["read"]
repo = Path(__file__).resolve().parents[2]
if len(sys.argv) not in (2, 3) or (len(sys.argv) == 3 and sys.argv[2] != "--headless-fixture"):
    raise SystemExit("Usage: export-lin-fonts.py image [--headless-fixture]")
out = Path(sys.argv[1])
out.mkdir(parents=True, exist_ok=True)
source = read(repo / "Lin/Mod/Fonts.odc")
assert source.count("\ufffc") == 3
source = source.replace("\ufffc", "")

def replace(old, new):
    global source
    assert source.count(old) == 1, old
    source = source.replace(old, new)

# Preserve the original checked narrowing and string capacities, but
# express array conversion and concatenation with ordinary CP statements.
helper = """\tPROCEDURE NarrowName (IN name: ARRAY OF CHAR; OUT short: ARRAY OF SHORTCHAR);
        VAR i: INTEGER;
    BEGIN
        i := 0;
        WHILE name[i] # 0X DO short[i] := SHORT(name[i]); INC(i) END;
        short[i] := 0X
    END NarrowName;

    PROCEDURE JoinName (IN name: ARRAY OF CHAR; IN a,b,c: ARRAY OF SHORTCHAR;
                       OUT str: ARRAY OF SHORTCHAR);
        VAR i,j: INTEGER;
        PROCEDURE Append (IN s: ARRAY OF SHORTCHAR);
            VAR k: INTEGER;
        BEGIN
            k := 0;
            WHILE s[k] # 0X DO str[i] := s[k]; INC(i); INC(k) END
        END Append;
    BEGIN
        i := 0; j := 0;
        WHILE name[j] # 0X DO str[i] := SHORT(name[j]); INC(i); INC(j) END;
        str[i] := " "; INC(i); Append(a);
        str[i] := " "; INC(i); Append(b);
        str[i] := " "; INC(i); Append(c);
        str[i] := 0X
    END JoinName;

"""
replace("\tPROCEDURE MakePangoString*", helper + "\tPROCEDURE MakePangoString*")
# ParsePangoString owns the description created by Pango.
replace("\tEND ParsePangoString;", "\t\tPango.font_description_free(fdesc)\n\tEND ParsePangoString;")
replace('str := SHORT(typeface) + " " + s_weight + " " + s_slant + " " + s_size;',
        'JoinName(typeface, s_weight, s_slant, s_size, str);')
replace("VAR metrics: Pango.PangoFontMetrics; language: Pango.PangoLanguage;",
        "VAR metrics: Pango.PangoFontMetrics; language: Pango.PangoLanguage; shortAlias: ARRAY 64 OF SHORTCHAR;")
replace("Pango.font_description_set_family(font.desc, SHORT(font.alias));",
        "NarrowName(font.alias, shortAlias); Pango.font_description_set_family(font.desc, shortAlias);")
# Existing frontend retains 32-bit SYSTEM.TYP's historical type.
# Preserve the actual native descriptor address for the finalizer cache.
assert source.count("SYSTEM.TYP(Font)") == 3
source = source.replace("SYSTEM.TYP(Font)", "SYSTEM.VAL(SYSTEM.ADDRESS, SYSTEM.TYP(Font))")
if len(sys.argv) == 3:
    # TEST ONLY: use the real PangoCairo font map without a GDK display.
    # Keep the original LinFonts implementation otherwise identical.
    replace("Pango := LinGtk2Pango,", "Cairo := LinCairo, CP := LinCairoPango, Pango := LinGtk2Pango,")
    replace("PROCEDURE Init;\n\t\tVAR i, res: INTEGER;",
            "PROCEDURE Init;\n\t\tVAR i, res: INTEGER; surface: Cairo.cairo_surface_t; cr: Cairo.cairo_t;")
    replace("context := Gdk.gdk_pango_context_get();\n\t\tlayout := Pango.layout_new (context);",
            """surface := Cairo.cairo_image_surface_create(0, 1, 1);
        ASSERT(Cairo.cairo_surface_status(surface)=0);
        cr := Cairo.cairo_create(surface);
        layout := CP.pango_cairo_create_layout(cr);
        ASSERT(layout#NIL);
        context := Pango.layout_get_context(layout);
        Cairo.cairo_destroy(cr); Cairo.cairo_surface_destroy(surface);""")
(out / "LinFonts.cp").write_text(source, encoding="utf-8")
