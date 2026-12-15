#!/usr/bin/env python3
"""Where a passing track can go without overlapping anything (run once; its answers are fixed in tools/build_route.py, PASSING).

Needs build/branches_head.cpp and build/buildings_head.csv: the side tracks and the buildings as they stood before any passing track was drawn
(git show <commit before 0.1.76>:src/gen/branches.cpp and :data/howard_dempster_buildings.csv), build/streets_all.json and build/scene_report_for_route.txt.
"""
import re, json, csv, math, numpy as np
from scipy.spatial import cKDTree
R='/home/user/Electroliner/'
m=json.load(open(R+'build/route_meta.json')); line=np.load(R+'build/route_line.npy'); STEP=m['step']; HW=m['howard']
S=np.arange(len(line))*STEP
tan=np.gradient(line,axis=0); tan/=np.linalg.norm(tan,axis=1)[:,None]; right=np.stack([-tan[:,1],tan[:,0]],1)
tree=cKDTree(line)
def sl(p):
    p=np.asarray(p,float).reshape(-1,2); d,k=tree.query(p); rel=p-line[k]; return k*STEP+(rel*tan[k]).sum(1), (rel*right[k]).sum(1)
def enu(lat,lon): return np.array([math.radians(lon-m['lon0'])*m['RN']*math.cos(math.radians(m['lat0'])), -math.radians(lat-m['lat0'])*m['RM']])
def ll(p): return (m['lat0']+math.degrees(-p[1]/m['RM']), m['lon0']+math.degrees(p[0]/(m['RN']*math.cos(math.radians(m['lat0'])))))
LO,HI=-15.8,-4.8        # the strip a third track 4.27 m west of the southbound main needs, with its shoulder
obs=[]                  # (s, what)
# other railways' tracks as they were before any passing track was drawn
rows=[tuple(float(x) for x in g) for g in re.findall(r'\{(-?[\d.]+)f, (-?[\d.]+)f, (-?[\d.]+)f, (-?\d+), (-?\d+), (-?\d+)\}', open(R+'build/branches_head.cpp').read())]
B=np.array(rows[:-1]); s_,l_=sl(B[:,:2]); mk=(l_>LO-0.5)&(l_<HI)&(s_>HW+500)
obs+=[(float(x),'track') for x in s_[mk]]
# roads
for kind,w,pts in json.load(open(R+'build/streets_all.json')):
    p=np.array(pts,float)
    if len(p)<2: continue
    seg=np.linalg.norm(np.diff(p,axis=0),axis=1); d=np.concatenate([[0],np.cumsum(seg)])
    if d[-1]<1: continue
    q=np.column_stack([np.interp(np.arange(0,d[-1],4.0),d,p[:,0]),np.interp(np.arange(0,d[-1],4.0),d,p[:,1])])
    s2,l2=sl(q); mk=(l2>LO-w/2)&(l2<HI+w/2)&(s2>HW+500)
    obs+=[(float(x),'road') for x in s2[mk]]
# buildings standing in 1950 (before any passing track took ground)
for r in csv.DictReader(open(R+'build/buildings_head.csv')):
    if not r['status'].startswith(('kept','stand-in')): continue
    la,lo=float(r['lat']),float(r['lon'])
    if la<42.02: continue
    s2,l2=sl(enu(la,lo)); rad=math.sqrt(float(r['area_m2'] or 40))/2+2.5
    if l2[0]+rad>LO and l2[0]-rad<HI: obs.append((float(s2[0]),'building'))
# stations, crossings, streets over, bridges
for ln in open(R+'build/scene_report_for_route.txt'):
    for key in ('crossings','stations','streets over'):
        if ln.startswith(key): obs+=[(float(v),key[:-1] if key!='streets over' else 'street over') for v in re.findall(r'\((\d+(?:\.\d+)?),',ln)]
spans=[(a,b) for k,a,b in m['spans'] if k=='bridge']
obs.sort(); OS=np.array([o[0] for o in obs])
hd=np.unwrap(np.arctan2(tan[:,0],-tan[:,1]))
PASSING=[('Six Mile',42.8140),('Four Mile',42.7850),('Racine',42.7250),('51st Street, Kenosha',42.5880),('Winthrop Harbor',42.4815),('Zion',42.4460),('Briergate',42.1690),('Northbrook',42.1400),('Northfield',42.1000),('Lake Avenue, Glenview',42.0810)]
L=420.0
for nm,la in PASSING:
    z=enu(la,m['lon0'])[1]; cand=np.where(S>HW+1500,np.abs(line[:,1]-z),1e9); kc=int(cand.argmin()); sc=S[kc]
    found=None; why={}
    for sh in sorted(range(-1500,1501,10),key=abs):
        a=sc+sh-L/2; b=a+L
        i0,i1=int(a/STEP),int(b/STEP)
        if abs(hd[i1]-hd[i0])>0.10: why['curve']=why.get('curve',0)+1; continue
        if any(s0<b+40 and s1>a-40 for s0,s1 in spans): why['bridge']=why.get('bridge',0)+1; continue
        j0,j1=np.searchsorted(OS,[a-45,b+45])
        if j1>j0: w=obs[j0][1]; why[w]=why.get(w,0)+1; continue
        found=(a,b,sh); break
    if found:
        a,b,sh=found; c=line[int((a+b)/2/STEP)]; print("    ('%s', %.5f, %.5f),      # s = %.0f to %.0f (%.2f mi), %+d m from the place named"%(nm,*ll(c),a,b,(a+b)/2/1609.344,sh))
    else: print('# %s: no clear 420 m within 1500 m: in the way %s'%(nm,why))
