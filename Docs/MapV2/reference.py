"""Standalone geometry reference, not UE5 production solver. Requires shapely."""
import json, math, random, hashlib, argparse
from pathlib import Path
from shapely.geometry import Polygon
C=json.loads(Path(__file__).with_name('catalog.json').read_text())
def rng(seed,namespace): return random.Random(int.from_bytes(hashlib.sha256(f'{seed}|{namespace}'.encode()).digest()[:8],'big'))
def generate(seed,profile=0,size=None,overrides=None):
 p=C['profiles'][profile]; cfg=p['parameters']| (overrides or {}); size=size or p['defaultSize']
 if profile==0 and cfg['external']!=0: raise ValueError('Subterrâneo não admite exterior')
 for k,v in cfg.items():
  if k not in p['parameters'] or not 0<=v<=({'external':50,'corridor':40}.get(k,100)): raise ValueError(k)
 target=rng(seed,'budget').randint(*C['sizes'][size]); r=rng(seed,'geometry'); rr=rng(seed,'rooms'); lr=rng(seed,'loops'); chunks=[]; polys=[]; edges=[]; counts=[0]*25
 def make():
  t=r.random()*100; kind='Outdoor' if t<cfg['external'] else 'Corridor' if t<cfg['external']+cfg['corridor'] else 'Indoor'
  g=r.choice(C['geometries'][2:] if r.random()*100<cfg['geometry'] else C['geometries'][:2]); w=r.uniform(4,12); h=w if g['id']=='G01' else r.uniform(4,13)
  if kind=='Corridor': g=C['geometries'][1]; w=r.uniform(2.5,4); h=r.uniform(5,14)
  return kind,g,[(x*w,y*h) for x,y in g['vertices']]
 def segments(v): return list(zip(v,v[1:]+v[:1]))
 def add(kind,g,v,angle,parent=None):
  poly=Polygon(v); idx=len(chunks); room=None
  if kind=='Indoor':
   ws=[]
   for i,a in enumerate(C['rooms']):
    base=a['weights'][profile]; near=chunks[parent]['room'] if parent is not None else None; aff=C['affinity'][int(near[1:])-1][i] if near else 1
    ws.append((base/100)**(.25+2*cfg['identity']/100)*(1+cfg['coherence']/100*(aff-1))/(1+counts[i]*cfg['diversity']/35) if poly.area>=a['minAreaM2'] else 0)
   if not sum(ws): return False
   i=rr.choices(range(25),weights=ws)[0]; counts[i]+=1; room=C['rooms'][i]['id']
  chunks.append(dict(id=idx,kind=kind,geometry=g['id'],vertices=v,angle=angle,room=room)); polys.append(poly); return True
 kind,g,v=make(); add('Indoor',C['geometries'][1],[(0,0),(8,0),(8,8),(0,8)],0)
 for n in range(1,target):
  for attempt in range(600):
   ids=list(range(len(chunks))); parent=r.choice(ids)
   if r.random()*100<cfg['compactness']: parent=min(r.choices(ids,k=4),key=lambda i:polys[i].centroid.distance(polys[0].centroid))
   a,b=r.choice(segments(chunks[parent]['vertices'])); dx,dy=b[0]-a[0],b[1]-a[1]; L=math.hypot(dx,dy)
   kind,g,v=make(); c,d=r.choice(segments(v)); CLen=math.dist(c,d); clearance=1.4
   if min(L,CLen)<clearance: continue
   angle=math.atan2(-dy,-dx)-math.atan2(d[1]-c[1],d[0]-c[0]);
   if abs(math.sin(2*angle))>.15 and r.random()*100>cfg['angular']: continue
   t=(L-CLen)/2+(r.random()-.5)*(L+CLen-2*clearance)*cfg['offset']/100; u=(dx/L,dy/L)
   def rot(q): return (q[0]*math.cos(angle)-q[1]*math.sin(angle),q[0]*math.sin(angle)+q[1]*math.cos(angle))
   rc=rot(c); origin=(a[0]+u[0]*(t+CLen)-rc[0],a[1]+u[1]*(t+CLen)-rc[1]); vv=[(rot(q)[0]+origin[0],rot(q)[1]+origin[1]) for q in v]; poly=Polygon(vv)
   if not poly.is_valid or any(poly.intersection(q).area>1e-7 for q in polys): continue
   if not add(kind,g,vv,angle,parent): continue
   m=(max(0,t)+min(L,t+CLen))/2; edges.append(dict(a=parent,b=n,mid=[a[0]+u[0]*m,a[1]+u[1]*m])); break
  else: raise RuntimeError(f'Falha no chunk {n}/{target}')
 # Additional connections use shared boundary; no wall or window assembly here.
 pairs={(min(e['a'],e['b']),max(e['a'],e['b'])) for e in edges}
 for i in range(target):
  for j in range(i+1,target):
   if (i,j) in pairs: continue
   shared=polys[i].boundary.intersection(polys[j].boundary)
   if shared.length>=1.4 and lr.random()*100<cfg['loops']:
    q=shared.interpolate(.5,normalized=True); edges.append(dict(a=i,b=j,mid=[q.x,q.y]))
 out=dict(seed=str(seed),profile=p['id'],size=size,parameters=cfg,target=target,chunks=chunks,connections=edges,referenceOnly=True)
 out['hash']=hashlib.sha256(json.dumps(out,sort_keys=True,separators=(',',':')).encode()).hexdigest(); return out
if __name__=='__main__':
 a=argparse.ArgumentParser(); a.add_argument('--seed',default='695165094'); a.add_argument('--profile',type=int,default=1,choices=range(1,7)); a.add_argument('--size',choices=C['sizes']); a.add_argument('--output',default='manifest.json'); args=a.parse_args(); Path(args.output).write_text(json.dumps(generate(args.seed,args.profile-1,args.size),indent=2)); print(args.output)
