#!/usr/bin/env python3
"""Packt die Level aus DATA0.BLT (BOLT-Archiv) fuer tests/random_levels_test.cpp aus.

  scripts/extract-levels.py DATA0.BLT ZIELORDNER      (Ziel in work/, nicht in Git)

Je Level-Objekt entsteht eine .bin, dazu levels.txt mit den Versaetzen seiner Wegnetze."""
import struct, sys, os

b = open(sys.argv[1], 'rb').read()
out = sys.argv[2]
os.makedirs(out, exist_ok=True)
u = lambda d, o: struct.unpack_from('<I', d, o)[0]

def unpack(p, size):
    o = bytearray(); length = back = more = 0
    while len(o) < size:
        c = b[p]; p += 1
        if c < 0x80:                      # Rueckgriff
            length = (length << 3) + (c >> 4 & 7) + more + 2
            s = len(o) - ((back << 4) + (c & 15) + 1)
            for i in range(length): o.append(o[s + i])
            length = back = more = 0
        elif c < 0x90:                    # unveraenderte Bytes
            length = (length << 4) + (c & 15) + 1
            o += b[p:p + length]; p += length; length = more = 0
        elif c < 0xA0: back = c >> 2 & 3; length = c & 3; more += 1
        elif c < 0xC0: length = (length << 5) + (c & 31); more += 1
        else: back = (back << 6) + (c & 63); more += 1
    return bytes(o[:size])

def nets(d):
    r = []
    for a in range(0, len(d) - 0xE4 - 40, 4):
        n, k = u(d, a + 0xC0), u(d, a + 0xC4)
        if not (8 <= n <= 600 and 0 < k <= n and a + 0xE4 + 20 * n <= len(d)): continue
        f = [struct.unpack_from('<4h', d, a + 0xE4 + 20 * i + 8) for i in range(n)]
        links = [(i, s, v) for i in range(n) for s, v in enumerate(f[i]) if v >= 0]
        if len(links) >= n and all(v < n and f[v][s + 2 & 3] == i for i, s, v in links): r.append(a)
    return r

index = open(os.path.join(out, 'levels.txt'), 'w'); count = 0
for g in range(b[11] or 256):
    for k in range(b[16 + 16 * g + 3] or 256):
        q = u(b, 16 + 16 * g + 8) + 16 * k
        size, off = u(b, q + 4), u(b, q + 8)
        if size < 0x4000: continue
        d = b[off:off + size] if b[q] & 8 else unpack(off, size)
        if u(d, 0) != 0x10003 or not 0 < u(d, 32) < size - 0x100: continue
        d = d[u(d, 32):]; areas = nets(d)
        if not areas: continue
        name = '%02x%02x.bin' % (g, k)
        open(os.path.join(out, name), 'wb').write(d); count += 1
        index.write(name + ''.join(' %d' % a for a in areas) + '\n')
print(count, 'Level mit Wegnetz')
