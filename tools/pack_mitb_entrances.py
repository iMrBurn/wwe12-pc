"""Packs the 17 Money in the Bank briefcase entrances into port/res/mitb_2k25.bin (embedded in wwe12.exe, resource 104).

Usage: python -I tools/pack_mitb_entrances.py <mods/.svrmods/Entrances> [out]

The folder holds the entrance mods entrance_MITB_* made by tools/dev/svr_pack_entrance.cpp from BryanCisf's pack
(WWE 2K25's entrances in SvR 2011's format). The game writes them back there at start-up (wwe12_arena_pages.cpp,
InstallMitbEntrances) under the numbers 344 up: free in WWE '12, and the last ones the Mod Maker gives (499 down), so a
player's own added entrances rarely have them; another free one is taken then.
THE OUTPUT IS WWE 2K25 GAME DATA. It is in the repository and in the exe by the user's own decision of 2026-12-25
(docs/donnees_autorisees.md); nothing else of that game goes there but the cash-in scene of the same decision.
Format, little-endian: "AR11", u32 count, then per file: u16 name length, name (forward slashes), u32 size, bytes.
"""
import re
import struct
import sys
from pathlib import Path

FIRST = 344
# (raised at each change: the game replaces the copies it wrote before, an older version in their manifest)
VERSION = "1.0"


def main():
    src = Path(sys.argv[1])
    out = Path(sys.argv[2]) if len(sys.argv) > 2 else Path(__file__).resolve().parents[1] / "port" / "res" / "mitb_2k25.bin"
    dirs = sorted(d for d in src.glob("entrance_MITB_*") if (d / "manifest.txt").is_file())
    if len(dirs) != 17:
        sys.exit(f"{len(dirs)} entrances, 17 expected")
    files = []
    for i, d in enumerate(dirs):
        text = (d / "manifest.txt").read_text("utf-8")
        name, own = re.search(r"^name=(.+)$", text, re.M)[1].strip(), int(re.search(r"^entrance_own=(\d+)", text, re.M)[1])
        manifest = (f"game=wwe12\ntype=entrance\nid={d.name}\nname={name}\nversion={VERSION}\nentrance_own={FIRST + i}\n"
                    f"description={name}: an entrance with the Money in the Bank briefcase (BryanCisf): comes with the game.\n"
                    "private=1\n")
        files.append((f"{d.name}/manifest.txt", manifest.encode()))
        for kind in ("EVP", "EVZ", "GMEV"):
            files.append((f"{d.name}/superstar/entrance/{kind}_{FIRST + i}.bin",
                          (d / "superstar" / "entrance" / f"{kind}_{own}.bin").read_bytes()))
    blob = bytearray(b"AR11" + struct.pack("<I", len(files)))
    for name, data in files:
        name = name.encode()
        blob += struct.pack("<H", len(name)) + name + struct.pack("<I", len(data)) + data
    out.write_bytes(blob)
    print(f"{len(dirs)} entrances, {len(files)} files, {len(blob)} bytes -> {out}")


if __name__ == "__main__":
    main()
