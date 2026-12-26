"""Packs the Money in the Bank cash-in scene into port/res/cashin_2k25.bin (embedded in wwe12.exe, resource 105).

Usage: python -I tools/pack_cash_in_scene.py <act record made by tools/dev/svr_scene_convert.cpp> [out]

The record is WWE 2K25's cash-in scene, from BryanCisf's pack (K25_CashIn_Scene, UNVS 1097 in SvR 2011's format), converted
to WWE '12's act 32239: four people, the briefcase's path and the camera. The briefcase itself and the ropes come from the player's own game
(wwe12_universe_cash_pause.h). THE OUTPUT IS WWE 2K25 GAME DATA, in the repository and in the exe by the user's own decision
of 2026-12-25 (docs/donnees_autorisees.md). Format: tools/pack_mitb_entrances.py's.
"""
import struct
import sys
import zlib
from pathlib import Path


def main():
    data = Path(sys.argv[1]).read_bytes()
    out = Path(sys.argv[2]) if len(sys.argv) > 2 else Path(__file__).resolve().parents[1] / "port" / "res" / "cashin_2k25.bin"
    blocks = struct.unpack(">I", data[0x48:0x4C])[0]
    names = [data[0x70 + 0x28 * i + 4:0x70 + 0x28 * i + 12].decode() for i in range(blocks)]
    if names != [f"{y:08d}" for y in (0, 1, 2, 3, 6, 60, 61, 62)]:
        sys.exit(f"unexpected blocks: {names}")
    z = zlib.compressobj(9, zlib.DEFLATED, -15)
    packed = z.compress(data) + z.flush()
    name = b"32239.bin"
    out.write_bytes(b"AZ11" + struct.pack("<IH", 1, len(name)) + name + struct.pack("<II", len(data), len(packed)) + packed)
    print(f"{len(data)} bytes, {len(packed)} packed -> {out}")


if __name__ == "__main__":
    main()
