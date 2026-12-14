#!/usr/bin/env python3
# Does a building of today's map show on the 1951 air photograph? A small classifier, trained
# where the City of Milwaukee's assessor gives the year built, applied where no year exists.
# Reads build/wis/osm_buildings.json, build/wis/assessor_parcels_mke.csv and the photograph's
# tiles in build/wis/air1951/ (Milwaukee County aerial_1951 image service); writes
# build/wis/photo1951.csv, which tools/build_scene.py reads.
#
# The tiles were asked for 0.006 degrees of latitude by 0.008 of longitude at 1310 x 1334
# pixels. The server keeps its pixels square in degrees, so each tile really spans 0.00815
# degrees of latitude about the centre of what was asked (it says so in its reply's extent):
# tiles overlap north and south, and a point is read from the tile whose centre is nearest.
import json, csv, math, glob, os, sys, numpy as np
from PIL import Image, ImageDraw
from scipy.spatial import cKDTree
R=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','build','wis')+'/'; DLA,DLO,W,H=0.006,0.008,1310,1334; LA0=42.840
tiles={}
for f in glob.glob(R+'air1951/t_*.jpg'):
    la,w=map(float,os.path.basename(f)[2:-4].split('_')); tiles[(int(round((la-LA0)/DLA)),int(round(w/DLO+0.5)))]=f
cache={}
def tile(r,m):
    if (r,m) not in tiles: return None
    if (r,m) not in cache:
        if len(cache)>40: cache.clear()
        cache[(r,m)]=np.asarray(Image.open(tiles[(r,m)]).convert('L'),dtype=np.float32)
    return cache[(r,m)]
DLA_REAL=DLO*H/W                                               # what a tile really spans north to south
def row_of(lat): return int(math.floor((lat-LA0)/DLA))               # the tile row whose centre is nearest
def gpx(lat,lon,r): return (lon/DLO+0.5)*W, (LA0+(r+0.5)*DLA-lat)/DLA_REAL*H+H/2   # x across the row (global), y down within row r
def window(cx,cy,hw,r):
    x0,y0=int(cx)-hw,int(cy)-hw; out=np.full((2*hw,2*hw),np.nan,np.float32)
    for m in {x0//W,(x0+2*hw-1)//W}:
        t=tile(r,m)
        if t is None: continue
        tx0=m*W
        a0,a1=max(x0,tx0),min(x0+2*hw,tx0+W); b0,b1=max(y0,0),min(y0+2*hw,H)
        if a1>a0 and b1>b0: out[b0-y0:b1-y0,a0-x0:a1-x0]=t[b0:b1,a0-tx0:a1-tx0]
    return out,x0,y0
els=[e for e in json.load(open(R+'osm_buildings.json'))['elements'] if e['type']=='way' and 'geometry' in e and LA0<e['geometry'][0]['lat']<43.0]
print('footprints in range',len(els),flush=True)
par=[r for r in csv.DictReader(open(R+'assessor_parcels_mke.csv'))]
pll=np.array([[float(r['lat']),float(r['lon'])] for r in par]); k=math.cos(math.radians(42.93))
ptree=cKDTree(np.column_stack([pll[:,0]*111320,pll[:,1]*111320*k]))
feats=[]; meta=[]
HW=70
yy,xx=np.mgrid[0:2*HW,0:2*HW]
def dil(m,n):
    o=m.copy()
    for _ in range(n): o=o|np.roll(o,1,0)|np.roll(o,-1,0)|np.roll(o,1,1)|np.roll(o,-1,1)
    return o
for n_,e in enumerate(els):
    g=e['geometry']; la=np.array([p['lat'] for p in g]); lo=np.array([p['lon'] for p in g])
    r_=row_of(la[:-1].mean()); px,py=gpx(la,lo,r_); cx,cy=px[:-1].mean(),py[:-1].mean()
    area=0.5*abs(np.dot(px,np.roll(py,-1))-np.dot(py,np.roll(px,-1)))*(DLO*111320*math.cos(math.radians(43))/W)*(DLA_REAL*111320/H)
    if area<45 or area>6000 or (px.max()-px.min())>80 or (py.max()-py.min())>80: continue
    img,x0,y0=window(cx,cy,HW,r_)
    if np.isnan(img).any(): continue
    im=Image.new('1',(2*HW,2*HW)); ImageDraw.Draw(im).polygon(list(zip(px-x0,py-y0)),fill=1); M=np.asarray(im,bool)
    if M.sum()<60: continue
    ring=dil(M,16)&~dil(M,4); edge=dil(M,3)&~(~dil(~M,3))
    edge=dil(M,3)&dil(~M,3)
    gy_,gx_=np.gradient(img); G=np.hypot(gx_,gy_); gm=G.mean()+1e-3; sd=img.std()+1e-3
    best=None; zero=None
    for dy in range(-16,17,4):
        for dx in range(-16,17,4):
            Ms=np.roll(np.roll(M,dy,0),dx,1); Rs=np.roll(np.roll(ring,dy,0),dx,1); Es=np.roll(np.roll(edge,dy,0),dx,1)
            c=abs(img[Ms].mean()-img[Rs].mean())/sd; ed=G[Es].mean()/gm; hom=img[Ms].std()/sd
            sc=c+0.5*ed-0.3*hom
            if dx==0 and dy==0: zero=(c,ed,hom)
            if best is None or sc>best[0]: best=(sc,c,ed,hom)
    d,i=ptree.query([la[:-1].mean()*111320,lo[:-1].mean()*111320*k]); yr=0
    if d<32 and par[i]['year_built']: yr=int(par[i]['year_built'])
    feats.append([best[1],best[2],best[3],zero[0],zero[1],zero[2],math.log(area),sd/40.0,img.mean()/128.0]); meta.append((e['id'],la[:-1].mean(),lo[:-1].mean(),yr,area,d))
    if n_%5000==0: print(n_,len(feats),flush=True)
X=np.array(feats); yr=np.array([m[3] for m in meta])
mu,sg=X.mean(0),X.std(0)+1e-9; Z=np.column_stack([(X-mu)/sg,np.ones(len(X))])
lab=np.where((yr>0)&(yr<=1950),1,np.where(yr>=1953,0,-1)); tr=np.nonzero(lab>=0)[0]
print('labelled: %d stood in 1950, %d built 1953 or later; unlabelled %d'%((lab==1).sum(),(lab==0).sum(),(lab<0).sum()),flush=True)
def fit(Zt,yt,it=3000,lr=0.3,l2=1e-3):
    w=np.zeros(Zt.shape[1]); wt=np.where(yt==1,0.5/max(1,(yt==1).sum()),0.5/max(1,(yt==0).sum()))*len(yt)
    for _ in range(it):
        p=1/(1+np.exp(-Zt@w)); w-=lr*((Zt.T@((p-yt)*wt))/len(yt)+l2*w)
    return w
rng=np.random.default_rng(1); perm=rng.permutation(tr); folds=np.array_split(perm,5); acc=[];tp=fp=tn=fn=0
for f in folds:
    rest=np.setdiff1d(tr,f); w=fit(Z[rest],lab[rest].astype(float)); p=1/(1+np.exp(-Z[f]@w))>0.5
    tp+=int((p&(lab[f]==1)).sum()); fp+=int((p&(lab[f]==0)).sum()); tn+=int((~p&(lab[f]==0)).sum()); fn+=int((~p&(lab[f]==1)).sum())
print('5-fold: old buildings found %.1f%%, new buildings rejected %.1f%%, overall %.1f%%'%(100*tp/max(1,tp+fn),100*tn/max(1,tn+fp),100*(tp+tn)/max(1,tp+fp+tn+fn)),flush=True)
w=fit(Z[tr],lab[tr].astype(float)); P=1/(1+np.exp(-Z@w))
with open(R+'photo1951.csv','w',newline='') as fh:
    c=csv.writer(fh); c.writerow(['osm_id','lat','lon','assessor_year','area_m2','p_stood_1951'])
    for m,p in zip(meta,P): c.writerow([m[0],'%.6f'%m[1],'%.6f'%m[2],m[3] or '',int(m[4]),'%.3f'%p])
und=(yr==0); print('no assessor year: %d footprints, %d judged standing in 1951'%(und.sum(),(P[und]>0.5).sum()))
print('weights',np.round(w,2))
