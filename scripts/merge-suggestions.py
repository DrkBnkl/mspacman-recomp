#!/usr/bin/env python3
"""Uebernimmt Funktionsadressen aus --suggest-config-Dateien in game/mspacman.toml.

    python3 scripts/merge-suggestions.py work/*/next.toml
"""
import pathlib, re, sys

toml = pathlib.Path(__file__).resolve().parent.parent / "game" / "mspacman.toml"
text = toml.read_text()


def addresses(block):  # ohne Kommentare: darin stehen Fundstellen, keine Funktionen
    return {int(x, 16) for x in re.findall(r"0x[0-9A-Fa-f]{8}", re.sub(r"#.*", "", block))}


found = re.search(r"^extra = \[(.*?)\]\s*$", text, re.S | re.M)
known = addresses(found.group(1))
new = set()
for name in sys.argv[1:]:
    m = re.search(r"^extra = \[(.*?)\]", pathlib.Path(name).read_text(), re.S | re.M)
    if m:
        new |= addresses(m.group(1))
every = sorted(known | new)
body = "extra = [\n" + "".join(f"  0x{a:08X},\n" for a in every) + "]\n"
toml.write_text(text[: found.start()] + body + text[found.end():].lstrip("\n"))
print(f"{len(new - known)} neu, {len(every)} insgesamt")
