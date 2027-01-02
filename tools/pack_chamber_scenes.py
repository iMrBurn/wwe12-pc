"""Packs the Elimination Chamber's door scenes into port/res/chamber_2k19.bin (embedded in wwe12.exe, resource 106).

Usage: python -I tools/pack_chamber_scenes.py <folder of the chamber_scene_*.bin files> [out]

The files are WWE 2K19's Chamber entrances converted for WWE '12 (docs/etude_scene_entree_chamber.md): a superstar's
skeleton, his way and the camera; no model, no picture, no sound. THE OUTPUT IS WWE 2K19 GAME DATA
(docs/donnees_autorisees.md). Format: tools/pack_mitb_entrances.py's. The names: chamber_door::kSceneFiles.
"""
import struct
import sys
import zlib
from pathlib import Path

NAMES = ["279", "men_2", "men_3", "men_4", "men_5", "men_6", "women_1", "women_2", "women_3", "women_4",
         "100", "101", "102", "103", "161", "324", "334", "337", "343"]


def main():
    src = Path(sys.argv[1])
    out = Path(sys.argv[2]) if len(sys.argv) > 2 else Path(__file__).resolve().parents[1] / "port" / "res" / "chamber_2k19.bin"
    body, whole = b"", 0
    for name in NAMES:
        data = (src / f"chamber_scene_{name}.bin").read_bytes()
        if data[:4] != b"CDS1":
            sys.exit(f"{name}: not a scene file")
        z = zlib.compressobj(9, zlib.DEFLATED, -15)
        packed = z.compress(data) + z.flush()
        key = name.encode()
        body += struct.pack("<H", len(key)) + key + struct.pack("<II", len(data), len(packed)) + packed
        whole += len(data)
    out.write_bytes(b"AZ11" + struct.pack("<I", len(NAMES)) + body)
    print(f"{len(NAMES)} scenes, {whole} bytes, {len(body) + 8} packed -> {out}")


if __name__ == "__main__":
    main()
