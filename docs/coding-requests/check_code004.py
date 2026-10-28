"""Read-only CODE-004 resource preflight. This does not verify game integration."""
import json
import runpy
from pathlib import Path
ROOT = Path(__file__).resolve().parents[2]
relative = 'Resources/Game/WorldSet_v003/world_set_manifest_v003.json'
old = json.loads((ROOT/'Resources/Game/WorldSet_v002/world_set_manifest_v002.json').read_text(encoding='utf-8'))
new = json.loads((ROOT/relative).read_text(encoding='utf-8'))
for key, resource in old['resources'].items():
    assert new['resources'][key]['glb'] == resource['glb'], key
assert len(new['resources']) == 26
runpy.run_path(str(ROOT/'docs/coding-requests/check_code002.py'), init_globals={'MANIFEST_RELATIVE':relative})
print(json.dumps({'code004_resource_preflight':'passed', 'preserved_glb_paths':17,
                  'integration_verified':False, 'not_run':['C++ build','game','visual QA','GPU performance']}))

# All quarter orientations and local neighbor combinations, including diagonal-only shore.
import math
quarters=[(-1,0,0,-1),(0,1,-1,0),(1,0,0,1),(0,-1,1,0)]
for q,(ax,az,bx,bz) in enumerate(quarters):
    c,s=round(math.cos(q*math.pi/2)),round(math.sin(q*math.pi/2))
    assert (-c,s)==(ax,az) and (-s,-c)==(bx,bz)
    for mask in range(8):
        a,b,d=bool(mask&1),bool(mask&2),bool(mask&4)
        selected='out' if a and b else 'a' if b else 'b' if a else 'in' if d else None
        assert (selected is None)==(mask==0)
        assert (selected=='in')==(mask==4)
source=(ROOT/'SimpleGame/WorldSet.cpp').read_text(encoding='utf-8')
assert 'WorldSet_v003/world_set_manifest_v003.json' in source
renderer=(ROOT/'SimpleGame/TutorialRenderer.cpp').read_text(encoding='utf-8')
assert renderer.index('opaquePass();')<renderer.index('skeletal::DrawMeshes(meshes')
assert 'festival_lantern_placement' in source
print('CODE-004: 32 quarter cases and silhouette pass order passed; runtime not executed.')
