# Per-thread view of a time window: python -I samples_window.py samples.txt wwe12.map <start_ms> <end_ms> <tid>...
import sys,re,bisect,collections
S,M,t0,t1=sys.argv[1],sys.argv[2],int(sys.argv[3]),int(sys.argv[4])
tids=sys.argv[5:]
syms=[]
for l in open(M,errors='replace'):
    p=l.split()
    if len(p)>=4 and re.fullmatch(r'[0-9a-fA-F]{4}:[0-9a-fA-F]{8}',p[0]) and re.fullmatch(r'[0-9a-fA-F]{16}',p[2]): syms.append((int(p[2],16),p[1]))
syms.sort(); K=[s[0] for s in syms]
def nm(f):
    m,_,o=f.partition('+0x')
    if m!='wwe12.exe': return m
    i=bisect.bisect_right(K,0x140000000+int(o,16))-1
    return syms[i][1][:70]
st={t:{'n':0,'run':0,'wait':collections.Counter(),'self':collections.Counter()} for t in tids}
rounds=set()
for l in open(S,errors='replace'):
    p=l.rstrip('\n').split(' ',3)
    if len(p)<4: continue
    ms=int(p[0])
    if ms<t0 or ms>t1: continue
    rounds.add(ms)
    if p[1] not in st: continue
    d=st[p[1]]; d['n']+=1
    fr=p[3].split(';')
    if fr[0].split('+')[0] in ('ntdll.dll','win32u.dll','KERNELBASE.dll'):
        ours=[nm(f) for f in fr if f.startswith('wwe12.exe+')][:3]
        d['wait'][' < '.join(ours)]+=1
    else:
        d['run']+=1; d['self'][nm(fr[0])]+=1
print('rounds',len(rounds))
for t,d in st.items():
    print(f'\n== {t}: samples {d["n"]} running {d["run"]} ({d["run"]*100/max(1,d["n"]):.0f}%)')
    for k,v in d['wait'].most_common(6): print(f'   wait {v*100/max(1,d["n"]):4.0f}%  {k}')
    for k,v in d['self'].most_common(8): print(f'   run  {v*100/max(1,d["n"]):4.0f}%  {k}')
