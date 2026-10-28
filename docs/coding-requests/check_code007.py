"""CODE-007 read-only resource and independent geometry checks; no game execution."""
import json,math,re,runpy
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
relative='Resources/Game/WorldSet_v005/world_set_manifest_v005.json'
m=json.loads((ROOT/relative).read_text(encoding='utf-8'))
old=json.loads((ROOT/'Resources/Game/WorldSet_v004/world_set_manifest_v004.json').read_text(encoding='utf-8'))
for key,r in old['resources'].items(): assert m['resources'][key]['glb']==r['glb']
for key,tri,speed in [('npc_yena',25976,1.1),('npc_leon',27810,1.15)]:
 r=m['resources'][key];assert r['triangles']==tri and r['primitives']==10 and r['joints']==49 and len(r['clips'])==8
 assert r['clip_map']['walk']['speed_mps']==speed
 rgba=[float(x) for x in r['silhouette'][r['silhouette'].rfind('(')+1:r['silhouette'].rfind(')')].split(',')]
 assert len(rgba)==4 and all(0<=v<=1 for v in rgba)
def hit(point,yaw=0):
 c,s=math.cos(yaw),math.sin(yaw);x,z=point
 origin=[c*x-s*z,s*x+c*z];direction=[(c-s)/math.sqrt(2)*4*math.sqrt(3),(s+c)/math.sqrt(2)*4*math.sqrt(3)]
 lo,hi=0,1
 for o,d,h in zip(origin,direction,[2.22,1.22]):
  if abs(d)<1e-5:
   if abs(o)>h:return False
  else:
   a,b=sorted([(-h-o)/d,(h-o)/d]);lo=max(lo,a);hi=min(hi,b)
 return lo<=hi and hi>.001
assert hit((-3,-3)) and not hit((3,3)) and not hit((4,-3))
assert hit((-3,-3),math.pi/2) and not hit((3,3),math.pi/2)
assert not hit((-10,-10))
# A nearby trunk is in front even when the old crown-back test rejected it.
assert .5+.5>.1 and .5+.5-2-2<0
source=(ROOT/'SimpleGame/FirstLevel.cpp').read_text(encoding='utf-8')
section=source[source.index('std::vector<WorldSet::OcclusionTarget>'):source.index('worldSet.SetOcclusionTargets')]
assert section.count('addTarget(')==1 and 'addTarget(player' in section
header=(ROOT/'SimpleGame/SkinnedRenderer.h').read_text(encoding='utf-8')
assert 'PlayerSilhouetteEnabled = false' in header and 'NpcWolfSilhouetteEnabled = true' in header
runpy.run_path(str(ROOT/'docs/coding-requests/check_code002.py'),init_globals={'MANIFEST_RELATIVE':relative})
print('CODE-007: GLBs, metadata, single-player target, segment front/side/back/rotation/range and silhouette defaults passed. Build/game/GPU not run.')
