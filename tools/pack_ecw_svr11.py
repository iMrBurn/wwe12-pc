"""Packs SvR 2011's ECW arena, made with the Mod Maker, into port/res/ecw_svr11.bin (embedded in wwe12.exe, resource 103).

Usage: python -I tools/pack_ecw_svr11.py <arena mod folder> [out]

The folder is the Mod Maker's added arena made from the user's own SvR 2011 (pac/bg/bg02.pac), playing as Fatal 4-Way:
mods/.svrmods/Arenas/newarena_bg05_ECW__SvR_2011_ (manifest.txt, arena/arena.pac, banner.dds, card_mb.pac, card_mf.pac,
etex_hd.pac, transition.bik). The game writes it back there at start-up (wwe12_arena_pages.cpp, InstallShippedArena).
THE OUTPUT IS SvR 2011 GAME DATA. It is in the repository and in the exe by the user's own decision of 2026-12-24
(docs/donnees_autorisees.md); nothing else of a game goes there.
Format, little-endian: "AR11", u32 count, then per file: u16 name length, name (forward slashes), u32 size, bytes.
"""
import struct
import sys
from pathlib import Path

DESCRIPTION = "description=ECW (SvR 2011), ported from SvR 2011, playing as Fatal 4-Way: comes with the game.\n"
# (raised at each new arena: the game replaces a copy it wrote before, its manifest different)
# 1.1: the stage covers 3 cm behind their screens and the minitron's picture flat (port_svr_arena::StageCover, 2026-12-24)
# 1.2: all of SvR 2011's ECW that WWE '12 reads (the user: "ECW par défaut, pas prendre d'une base", 2026-12-24): its
#      own match lights (light sets 10-14 of banks 30000 / 31010 from SvR 2011's bg02.pac, scaled 10 times) and its own
#      light map aud_lightmap stretched square as fade_lightmap00 / 01, instead of Fatal 4-Way's (found a bit dark).
#      Still Fatal 4-Way's: the ring's and the barricades' shapes (wearing ECW's pictures), the collision, small tables.
# 1.3: after the user's photos: WWE '12's match lights again (sets 10-14, and 100, 200-202, 2 to 8 times too strong:
#      SvR 2011's flood the ring, a white mat); aud_lightmap at WWE '12's level (its engine doubles the map: peak 128,
#      SvR 2011's 255), 40% less red; the minitron's see-through "reflections" on the stage floor folded away (models
#      214, 234, 806, 807: the floor under them wasn't drawn, a dark arc at the minitron's foot).
VERSION = "version=1.3\n"


def main():
    src = Path(sys.argv[1])
    out = Path(sys.argv[2]) if len(sys.argv) > 2 else Path(__file__).resolve().parents[1] / "port" / "res" / "ecw_svr11.bin"
    files = sorted(p for p in src.rglob("*") if p.is_file() and p.name != "disabled")
    blob = bytearray(b"AR11" + struct.pack("<I", len(files)))
    for p in files:
        name = p.relative_to(src).as_posix()
        data = p.read_bytes()
        if name == "manifest.txt":
            lines = data.decode("utf-8").splitlines(keepends=True)
            data = "".join(DESCRIPTION if l.startswith("description=") else VERSION if l.startswith("version=") else l
                           for l in lines).encode("utf-8")
        name = name.encode()
        blob += struct.pack("<H", len(name)) + name + struct.pack("<I", len(data)) + data
    out.write_bytes(blob)
    print(f"{len(files)} files, {len(blob)} bytes -> {out}")


if __name__ == "__main__":
    main()
