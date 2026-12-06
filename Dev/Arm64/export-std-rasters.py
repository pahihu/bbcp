#!/usr/bin/env python3
"""Export the original shared raster model and PNG decoder."""
from pathlib import Path
from runpy import run_path
import sys

read = run_path(str(Path(__file__).with_name("export-foundation.py")))["read"]
repo = Path(__file__).resolve().parents[2]
out = Path(sys.argv[1])
for name in ("Rasters", "Inflate", "RastersPng"):
    s = read(repo / "Std/Mod" / (name + ".odc")).replace("\ufffc", "")
    end = "END Std" + name + "."
    s = s[:s.index(end)+len(end)] + "\n"
    if name == "Rasters":
        old = "PROCEDURE [code] SwapRB (c: Ports.Color): Ports.Color 0FH, 0C8H, 0C1H, 0C8H, 08H;"
        assert s.count(old) == 1
        s = s.replace(old, """PROCEDURE SwapRB (c: Ports.Color): Ports.Color;
    BEGIN
        RETURN ORD((BITS(c)*BITS(0FF00FF00H))+
            BITS(ASH(c MOD 100H,16)) + BITS(c DIV 10000H MOD 100H))
    END SwapRB;""")
    if name == "RastersPng":
        s = s.replace("SHORT(CHR(x))", "SHORT(CHR(x MOD 256))")
        s = s.replace("ASH(ORD(bt[0]), 24)", "ASH((ORD(bt[0])+128) MOD 256-128,24)")
        s = s.replace("RETURN r + g * 100H + b * 10000H + a * 1000000H",
                      "RETURN ORD(BITS(r)+BITS(ASH(g,8))+BITS(ASH(b,16))+BITS(ASH((a+128) MOD 256-128,24)))")
        s = s.replace("Log.String(sign$)", "LogSignature(sign)")
        old = 'sign # 89X+"PNG"+0DX+0AX+1AX+0AX'
        assert s.count(old) == 2
        s = s.replace(old, '~((sign[0]=89X)&(sign[1]=50X)&(sign[2]=4EX)&(sign[3]=47X)&(sign[4]=0DX)&(sign[5]=0AX)&(sign[6]=1AX)&(sign[7]=0AX))')
        anchor = "PROCEDURE LoadPng*"
        s = s.replace(anchor, """PROCEDURE LogSignature(IN sign: ARRAY OF SHORTCHAR);
    VAR wide: ARRAY 9 OF CHAR; i: INTEGER;
    BEGIN
        i:=0; WHILE (i<8)&(sign[i]#0X) DO wide[i]:=sign[i]; INC(i) END;
        wide[i]:=0X; Log.String(wide)
    END LogSignature;

    """ + anchor, 1)
    (out / ("Std" + name + ".cp")).write_text(s, encoding="utf-8")
