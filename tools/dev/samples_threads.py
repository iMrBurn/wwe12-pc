"""Analyse SVR_SAMPLE_STACKS output: '<index> <tid> <name> frame;frame;...' (leaf first).
usage: python -I samples_ana.py samples.txt wwe12.map [main_tid] [render_tid]"""
import sys, re, bisect, collections

samples_path, map_path = sys.argv[1], sys.argv[2]

syms = []
for line in open(map_path, errors='replace'):
    p = line.split()
    if len(p) >= 4 and re.fullmatch(r'[0-9a-fA-F]{4}:[0-9a-fA-F]{8}', p[0]) and re.fullmatch(r'[0-9a-fA-F]{16}', p[2]):
        syms.append((int(p[2], 16), p[1], p[-1]))
syms.sort()
keys = [s[0] for s in syms]
cache = {}

def name(frame):
    if frame in cache:
        return cache[frame]
    mod, _, off = frame.partition('+0x')
    if mod != 'wwe12.exe' or not off:
        r = (mod, mod)
    else:
        v = 0x140000000 + int(off, 16)
        i = bisect.bisect_right(keys, v) - 1
        n, obj = (syms[i][1], syms[i][2]) if i >= 0 else ('?', '?')
        r = (n, obj)
    cache[frame] = r
    return r

WAITMODS = ('ntdll.dll', 'win32u.dll', 'KERNELBASE.dll')

def category(n, obj):
    if obj in ('ntdll.dll', 'KERNELBASE.dll', 'KERNEL32.DLL', 'win32u.dll', 'USER32.dll', 'ucrtbase.dll'):
        return 'os'
    if obj in ('rexruntime.dll', 'rexgpu-xenos.dll'):
        return 'sdk'
    if obj.endswith('.dll'):
        return 'driver/other dll'
    if n in ('sub_82A76060', 'sub_82A76590'):
        return 'memory (memcpy/memset)'
    m = re.match(r'sub_(82[0-9A-F]{6})', n)
    if m:
        a = int(m.group(1), 16)
        if 0x82AA0000 <= a < 0x82AC0000 or a in (0x82880D68, 0x82872620, 0x82871FF0):
            return 'guest D3D'
        if obj.startswith('wwe12_recomp') or obj.startswith('wwe12_init') or 'recomp' in obj:
            return 'game code'
        return 'hook (' + obj + ')'
    if 'reblue' in obj or 'plume' in obj or obj.startswith(('device', 'draw', 'present', 'svr_', 'texture', 'frame_ring', 'resolve', 'shader', 'native_texture', 'physical_buffers', 'constant')):
        return 'native renderer'
    if obj.startswith('wwe12_') or 'native' in obj:
        return 'our hooks (' + obj + ')'
    if 'rex' in n.lower() or 'rex' in obj.lower():
        return 'sdk (static)'
    return 'other (' + obj + ')'

threads = collections.defaultdict(lambda: {'name': '', 'n': 0, 'wait': 0, 'self': collections.Counter(),
                                           'incl': collections.Counter(), 'cat': collections.Counter(),
                                           'waitwhere': collections.Counter()})
ticks = set()
for line in open(samples_path, errors='replace'):
    p = line.rstrip('\n').split(' ', 3)
    if len(p) < 4:
        continue
    idx, tid, tname, stack = p
    ticks.add(idx)
    t = threads[tid]
    t['name'] = tname
    t['n'] += 1
    frames = stack.split(';')
    leafmod = frames[0].partition('+0x')[0]
    # first frame that is ours (wwe12.exe) = where the thread is, in our terms
    first_ours = next((f for f in frames if f.startswith('wwe12.exe+')), None)
    if leafmod in WAITMODS:
        t['wait'] += 1
        if first_ours:
            t['waitwhere'][name(first_ours)[0]] += 1
        continue
    n0, o0 = name(frames[0])
    t['self'][n0] += 1
    t['cat'][category(n0, o0)] += 1
    seen = set()
    for f in frames:
        if f.startswith('wwe12.exe+'):
            nn = name(f)[0]
            if nn not in seen:
                seen.add(nn)
                t['incl'][nn] += 1

nt = len(ticks)
print(f'ticks {nt}')
rows = []
for tid, t in threads.items():
    act = t['n'] - t['wait']
    rows.append((act / max(1, nt), tid, t))
rows.sort(key=lambda r: -r[0])
tot_active = 0.0
print('\n== threads by share of ticks running (not in an OS wait) ==')
for frac, tid, t in rows[:30]:
    tot_active += frac
    top = ', '.join(f'{k} {v*100/max(1,t["n"]-t["wait"]):.0f}%' for k, v in t['self'].most_common(3))
    print(f'{frac*100:5.1f}%  tid {tid:>6} {t["name"][:28]:28}  samples {t["n"]}  | {top}')
print(f'sum of running shares (top 30): {tot_active:.2f} cores')

want = sys.argv[3:]
for tid in want:
    t = threads[tid]
    act = t['n'] - t['wait']
    print(f'\n######## tid {tid} {t["name"]}: running {act} of {t["n"]} ({act*100/max(1,t["n"]):.1f}%)')
    print('-- categories (self, running samples)')
    for k, v in t['cat'].most_common(12):
        print(f'  {v*100/max(1,act):5.1f}%  {k}')
    print('-- top 25 self')
    for k, v in t['self'].most_common(25):
        print(f'  {v*100/max(1,act):5.1f}%  {k}')
    print('-- top 25 inclusive')
    for k, v in t['incl'].most_common(25):
        print(f'  {v*100/max(1,act):5.1f}%  {k}')
    print('-- where it waits (first wwe12.exe frame under the OS wait)')
    for k, v in t['waitwhere'].most_common(10):
        print(f'  {v*100/max(1,t["n"]):5.1f}% of all  {k}')
