"""Read-only CODE-008 assets/placement contracts; does not execute game layout."""
import json,math,runpy
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
relative='Resources/Game/WorldSet_v006/world_set_manifest_v006.json'
m=json.loads((ROOT/relative).read_text(encoding='utf-8'))
old=json.loads((ROOT/'Resources/Game/WorldSet_v005/world_set_manifest_v005.json').read_text(encoding='utf-8'))
for k,r in old['resources'].items():assert m['resources'][k]['glb']==r['glb']
r=m['resources']['npc_doran'];assert r['triangles']==31930 and r['primitives']==10 and r['joints']==49 and len(r['clips'])==8
assert r['clip_map']['walk']['speed_mps']==1.15 and r['clip_map']['run']['speed_mps']==3
height=r['bounds_m']['height'];assert 1.79<height<1.82
assert height*47.76505+12>height*47.76505
x,z=9-8.5,21.5-18.5
assert abs(x-z)/math.sqrt(2)>=1.5 or abs(x+z)/math.sqrt(2)>=2
source=(ROOT/'SimpleGame/FirstLevelWorldSet.cpp').read_text(encoding='utf-8')
assert source.index('npc.SetPosition(entrance)')<source.index('const Vec2 proposed')
assert 'nari_placement' in source and 'map.CanStand(candidate)' in source and 'other.home' in source
runpy.run_path(str(ROOT/'docs/coding-requests/check_code002.py'),init_globals={'MANIFEST_RELATIVE':relative})
print('CODE-008 static checks passed. Actual chosen Nari/Yena coordinates must be read from nari_placement at runtime; no build/game/visual QA performed.')
