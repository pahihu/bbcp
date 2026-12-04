#!/usr/bin/env python3
"""Read-only source extraction for the original BlackBox foundation ODCs.
The text-model store format follows Darwin/arm64/odc.c. Embedded views
become U+FFFC (in these sources they occur in documentation comments).
This is a build-time source export, not the native document loader.
"""
import pathlib
import struct
import sys

def read(path):
    d = path.read_bytes()
    types, stores = [], {}
    def check(ok):
        if not ok:
            raise ValueError(f"Invalid or unsupported ODC: {path}")
    def u32(i):
        return struct.unpack_from("<I", d, i)[0]
    check(d[:8] == b"CDOo\0\0\0\0")
    def store(i, limit, depth=0):
        check(depth < 64 and 0 <= i < limit <= len(d))
        start, kind = i, d[i]
        i += 1
        typ = None
        if kind in (0x82, 0x83):
            while True:
                check(i < limit)
                k = d[i]
                i += 1
                if k == 0xf2:
                    check(i+4 <= limit and u32(i) < len(types))
                    typ = typ or types[u32(i)]
                    i += 4
                    break
                check(k in (0xf0, 0xf1))
                end = d.index(0, i, limit)
                name = d[i:end].decode("ascii")
                check(bool(name))
                types.append(name)
                typ = typ or name
                i = end+1
                if k == 0xf0:
                    break
            check(i+16 <= limit)
            nxt, down, size = u32(i+4), u32(i+8), u32(i+12)
            data = i+16
            end = data+size
            nxt = i+8+nxt if nxt else 0
            down = data+down-4 if down else 0
            check(not down or data <= down < end)
        else:
            check(kind in (0x80, 0x81, 0x84))
            end = i+(8 if kind == 0x80 else 12)
            check(end <= limit)
            data, down = end, 0
            n = u32(end-4)
            nxt = end+n if n or u32(end-8)&1 else 0
        check(end <= limit and (not nxt or end <= nxt < limit))
        stores[start] = (typ, data, end, down, nxt, kind)
        child = down
        while child:
            child = store(child, end, depth+1)
        return nxt
    check(store(8, len(d)) == 0)
    root = stores[8]
    check(root[0] == "Documents.StdDocumentDesc" and root[2] == len(d))
    body = stores[root[3]]
    view = stores[body[3]]
    model = stores[view[3]]
    check(body[0] == "Documents.ModelDesc" and view[0] == "TextViews.StdViewDesc" and model[0] == "TextModels.StdModelDesc")
    _, i, end, child, _, kind = model
    versions = 4+(kind == 0x83)
    check(i+versions+5 <= end and d[i:i+versions] == bytes(versions))
    i += versions
    version = d[i]
    i += 1
    raw = i+4+u32(i)
    i += 4
    check(version <= 1 and i < raw <= end)
    runs, attrs = [], 0
    while i < raw:
        idx = d[i]
        i += 1
        if idx == 255:
            break
        check(idx <= attrs <= 32)
        if idx == attrs:
            check(i == child and child in stores)
            _, _, i, _, child, _ = stores[child]
            attrs = min(attrs+1, 32)
        check(i+4 <= raw)
        n = u32(i)
        i += 4
        if not n:
            i += 8
            check(i == child and child in stores)
            _, _, i, _, child, _ = stores[child]
            runs.append((1, False, True))
        elif n > 0x7fffffff:
            check(version == 1 and not n&1)
            runs.append((2**32-n, True, False))
        else:
            runs.append((n, False, False))
    check(i == raw and d[i-1] == 255 and not child)
    out = []
    for n, wide, embedded in runs:
        check(raw+n <= end)
        if embedded:
            check(d[raw] == 2)
            out.append("\ufffc")
        else:
            for j in range(raw, raw+n, 2 if wide else 1):
                ch = d[j] | ((d[j+1]^128)<<8 if wide else 0)
                check(ch != 0 and not 0xd800 <= ch <= 0xdfff)
                out.append("\n" if ch == 13 else chr(ch))
        raw += n
    check(raw == end)
    return "".join(out)

def main():
    repo = pathlib.Path(__file__).resolve().parents[2]
    out = pathlib.Path(sys.argv[1])
    for name in ("Dates", "Fonts", "Log", "Ports", "Services", "Strings", "Dialog", "Stores", "Sequencers", "Models"):
        source = read(repo / "System" / "Mod" / (name+".odc"))
        if name == "Services":
            # The shared LP64 frontend types SYSTEM.TYP as INTEGER.
            # Explicitly preserve full descriptor addresses in Try/TryRec.
            for obj, count in (("a", 2), ("rec", 1)):
                old = f"SYSTEM.TYP({obj})"
                if source.count(old) != count:
                    raise ValueError("Services source changed: "+old)
                source = source.replace(old, f"SYSTEM.VAL(SYSTEM.ADDRESS, {old})")
        if name == "Dialog":
            # The native backend has not yet implemented general string
            # concatenation expressions. Preserve the complete strings using
            # a GC-owned, exactly sized temporary rather than clipping logs.
            helper = """	PROCEDURE Join (IN a, b, c, d, e: ARRAY OF CHAR): JoinString;
		VAR p: JoinString; n, i: INTEGER;
		PROCEDURE Append (IN s: ARRAY OF CHAR);
			VAR j: INTEGER;
		BEGIN
			j := 0; WHILE s[j] # 0X DO p[i] := s[j]; INC(i); INC(j) END
		END Append;
	BEGIN
		n := LEN(a$) + LEN(b$) + LEN(c$) + LEN(d$) + LEN(e$) + 1;
		NEW(p, n); i := 0;
		Append(a); Append(b); Append(c); Append(d); Append(e);
		p[i] := 0X; RETURN p
	END Join;

"""
            anchor = "\tPROCEDURE ReadStringFile"
            # TYPE declarations must precede the procedure declarations.
            source = source.replace("\tTYPE", "\tTYPE JoinString = POINTER TO ARRAY OF CHAR;\n", 1)
            source = source.replace(anchor, helper + anchor, 1)
            replacements = (
                ("'key not unique: \"#' + subsys + \":\" + tab.key[i] + '\"'", "Join('key not unique: \"#', subsys, \":\", tab.key[i]^$, '\"')^", 1),
                ("'resource file not found: \"#' + mod + \":\" + in + '\"'", "Join('resource file not found: \"#', mod, \":\", in, '\"')^", 1),
                ("'key not found: \"#' + mod + \":\" + in + '\"'", "Join('key not found: \"#', mod, \":\", in, '\"')^", 2),
                ('key + "[" + s + "]"', 'Join(key, "[", s, "]", "")^$', 1),
                ('Files.dir.GetFileName(mod + stringSuffix,', 'name := Join(mod, stringSuffix, "", "", "")^$; Files.dir.GetFileName(name,', 1),
            )
            # Explicit $ views give untagged interior pointers a NUL bound.
            replacements += (
                ('tab.key[i]^ = tab.key[i + 1]^', 'tab.key[i]^$ = tab.key[i + 1]^$', 1),
                ('tab.key[k]^ < in', 'tab.key[k]^$ < in', 1),
                ('tab.key[j]^ = in', 'tab.key[j]^$ = in', 1),
            )
            for old, new, count in replacements:
                if source.count(old) != count:
                    raise ValueError("Dialog source changed: " + old)
                source = source.replace(old, new)
        if name == "Stores":
            # Same bounded, GC-owned adapter as Dialog for the runtime
            # concatenation expression. Preserve the ODC serialization code.
            helper = """	PROCEDURE JoinText (IN a, b, c: ARRAY OF CHAR): JoinString;
		VAR p: JoinString; i: INTEGER;
		PROCEDURE Append (IN s: ARRAY OF CHAR);
			VAR j: INTEGER;
		BEGIN
			j := 0; WHILE s[j] # 0X DO p[i] := s[j]; INC(i); INC(j) END
		END Append;
	BEGIN
		NEW(p, LEN(a$) + LEN(b$) + LEN(c$) + 1); i := 0;
		Append(a); Append(b); Append(c); p[i] := 0X; RETURN p
	END JoinText;

"""
            source = source.replace("\tTYPE", "\tTYPE JoinString = POINTER TO ARRAY OF CHAR;\n", 1)
            anchor = "\tPROCEDURE (c: TrapCleaner) Cleanup"
            source = source.replace(anchor, helper + anchor, 1)
            for old, new in (
                ('"#System:"+x', 'JoinText("#System:", x, "")^'),
            ):
                if source.count(old) != 1:
                    raise ValueError("Stores source changed: " + old)
                source = source.replace(old, new)
        (out / (name+".cp")).write_text(source, encoding="utf-8")

if __name__ == "__main__":
    main()
