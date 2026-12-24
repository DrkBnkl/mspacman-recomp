#!/usr/bin/env python3
"""Sucht im Spielprogramm Zeiger auf Code, den der Uebersetzer nicht erreicht hat.

Gemeldet wird ein Ziel nur, wenn es ausserhalb aller bekannten Funktionen liegt, davor eine Funktion
endet (Ruecksprung, unbedingter Sprung oder Fuellbytes) und ab dort gueltiger Code bis zu einem
Ruecksprung steht. Ausgabe im Format von --suggest-config, fuer merge-suggestions.py.
"""
import bisect, json, pathlib, struct
import capstone

root = pathlib.Path(__file__).resolve().parent.parent
base = 0x8C010000
data = (root / "game/extracted/fs/1ST_READ.BIN").read_bytes()
functions = json.loads((root / "build/game/gen/mspacman.functions.json").read_text())
if isinstance(functions, dict):
    functions = functions.get("functions", functions)
num = lambda v: int(v, 0) if isinstance(v, str) else v
spans = sorted((num(f.get("entry", f.get("address"))), num(f["end"])) for f in functions)
starts = [s for s, _ in spans]
code_end = 0x8C150000
md = capstone.Cs(capstone.CS_ARCH_SH, capstone.CS_MODE_SH4 | capstone.CS_MODE_SHFPU)

def word(a): return struct.unpack_from("<H", data, a - base)[0]
def known(a):
    i = bisect.bisect_right(starts, a) - 1
    return i >= 0 and spans[i][0] <= a < spans[i][1]
def ends_before(a):
    w = word(a - 2)
    if w in (0x0009, 0x0000): return True
    prev = word(a - 4)
    return prev == 0x000B or prev & 0xF000 == 0xA000 or prev & 0xF0FF == 0x402B
def runs(a):
    for i in range(400):
        w = word(a + 2 * i)
        if w == 0x000B or w & 0xF0FF == 0x402B: return i >= 0
        if w & 0xF000 == 0xA000: return i >= 1 or word(a + 2) != 0
        if w == 0 or next(md.disasm(data[a - base + 2 * i:a - base + 2 * i + 2], a), None) is None: return False
    return False

found = {}
for off in range(0, len(data) - 3, 4):
    p = struct.unpack_from("<I", data, off)[0]
    if base < p < code_end and not p & 1 and not known(p) and ends_before(p) and runs(p):
        found.setdefault(p, []).append(base + off)
print("extra = [" + "".join(f"0x{p:08X},  # {len(v)} Zeiger, z. B. bei 0x{v[0]:08X}\n" for p, v in sorted(found.items())) + "]")
