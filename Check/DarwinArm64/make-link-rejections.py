"""Create isolated malformed OCF fixtures from the actual native image."""
import pathlib
import struct
import sys

root = pathlib.Path(sys.argv[1])
out = pathlib.Path(sys.argv[2])
out.mkdir()
kernel = (root / "System/Code/Kernel.ocf").read_bytes()
hooks = (root / "Darwin/Code/PlatformHooks.ocf").read_bytes()
bad = bytearray(hooks)
struct.pack_into("<I", bad, 4, 12)
(out / "wrong-processor.ocf").write_bytes(bad)
(out / "truncated.ocf").write_bytes(hooks[:27])
bad = bytearray(hooks)
bad[28:33] = b"\x80" * 5
(out / "malformed-number.ocf").write_bytes(bad)
(out / "duplicate-module.ocf").write_bytes(kernel)
(out / "missing-import.ocf").write_bytes((root / "Native/Code/Dyn.ocf").read_bytes())

bad = bytearray(hooks)
hs, ms, ds, cs = struct.unpack_from("<4I", bad, 8)
pos = hs + ms + ds + cs

def num():
    global pos
    value = shift = 0
    while True:
        b = bad[pos]
        pos += 1
        value |= (b & 127) << shift
        shift += 7
        if b < 128:
            return value - (1 << shift) if b & 64 else value

def site(link):
    return hs + ms + ds + link if link > 0 else hs - link

# Skip allocation and local section chains; capture a real fixup marker.
first_site = None
for _ in range(6):
    link = num()
    while link:
        num()
        while link:
            loc = site(link)
            assert struct.unpack_from("<I", bad, loc + 4)[0] == 0x11223344
            if first_site is None:
                first_site = loc
            link = struct.unpack_from("<I", bad, loc)[0] & 0xffffff
            if link & 0x800000:
                link -= 0x1000000
        link = num()
assert first_site is not None
marker = bytearray(bad)
marker[first_site + 4] ^= 1
(out / "bad-fixup-marker.ocf").write_bytes(marker)

# For the first ordinary import, alter a fingerprint but preserve the
# signed-number encoding length. Never alter a foreign symbol fingerprint.
count_pos = 28
# Decode header import names independently of the trailer.
oldpos = pos
pos = count_pos
count = num()
names = []
for _ in range(count + 1):
    end = bad.index(0, pos)
    names.append(bytes(bad[pos:end]))
    pos = end + 1
pos = oldpos
found = False
for imp in names[1:]:
    kind = num()
    while kind:
        end = bad.index(0, pos)
        pos = end + 1
        fp_pos = pos
        num()
        if not imp.startswith(b"$"):
            bad[fp_pos] ^= 1
            (out / "wrong-fingerprint.ocf").write_bytes(bad)
            found = True
            break
        # Foreign procedure chain.
        link = num()
        while link:
            num()
            while link:
                link = struct.unpack_from("<I", bad, site(link))[0] & 0xffffff
                if link & 0x800000:
                    link -= 0x1000000
            link = num()
        kind = num()
    if found:
        break
assert found, "fixture needs an ordinary import"
