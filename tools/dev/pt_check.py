# Lecture seule : verifie les sommes d un 00PaintTool.pt de WWE 12 (format lu dans sub_82A57078, verifie sur un vrai .pt le 2026-12-15).
# Usage : python -I tools/dev/pt_check.py <...\00PaintTool.pt\SaveData.Dat>
import struct, sys
d = open(sys.argv[1], 'rb').read()
S = 0x50468
print('size', hex(len(d)), 'header', d[:8].hex(), 'trailer', d[-4:].hex())
def u32(o): return struct.unpack_from('>I', d, o)[0]
def u16(o): return struct.unpack_from('>H', d, o)[0]
def s8(o): return struct.unpack_from('>b', d, o)[0]
tot = 0
for k in range(20):
    b = 8 + k * S
    s = sum(s8(b + i) for i in range(56, 64))
    s += sum(u32(b + o) for o in (0, 4, 8, 12, 16, 20, 24, 28, 32, 36, 64, 68))
    s += sum(struct.unpack_from('>65536I', d, b + 72))
    t = b + 0x40048
    s += sum(d[t + i] for i in (0, 1, 2, 7, 16, 17))
    s += sum(u16(t + i) for i in (3, 5, 8, 10, 12, 14, 18))
    s += sum(struct.unpack_from('>256I', d, t + 20))
    s += sum(d[t + 1044:t + 1044 + 65536])
    z = b + 0x5045C
    s += u16(z) + sum(d[z + i] for i in range(2, 8))
    s &= 0xFFFFFFFF
    st = u32(b + 0x50464)
    used = any(d[b + 72:b + 72 + 262144])
    print(k, 'hdr', d[b:b + 24].hex(), 'used' if used else 'empty', 'sum ok' if s == st else f'sum {s:08x} != {st:08x}', 'date', d[z:z + 8].hex())
    tot += st
print('sum of slot sums', hex(tot & 0xFFFFFFFF), 'bytes sum', hex(sum(d[8:-4]) & 0xFFFFFFFF))
