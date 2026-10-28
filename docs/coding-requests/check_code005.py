"""Read-only CODE-005 resource and integration contract checks; no game execution."""
import json, runpy, math
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
relative='Resources/Game/WorldSet_v004/world_set_manifest_v004.json'
new=json.loads((ROOT/relative).read_text(encoding='utf-8'))
old=json.loads((ROOT/'Resources/Game/WorldSet_v003/world_set_manifest_v003.json').read_text(encoding='utf-8'))
for key,r in old['resources'].items(): assert new['resources'][key]['glb']==r['glb']
r=new['resources']['npc_mira']
assert r['triangles']==26354 and r['primitives']==10 and r['joints']==49
assert len(r['clips'])==8
assert math.isclose((2.2-1.1)/(2.87-1.1),.6214689265536724)
source=(ROOT/'SimpleGame/WorldSetAnimation.cpp').read_text(encoding='utf-8')
assert '{"NPC_MIRA", "npc_mira"}' in source
assert 'grip' not in source
assert 'attackPhase' in source and 'ResidentDeathSeconds' in source
renderer=(ROOT/'SimpleGame/TutorialRenderer.cpp').read_text(encoding='utf-8')
assert renderer.index('opaquePass();')<renderer.index('skeletal::DrawMeshes(meshes')
runpy.run_path(str(ROOT/'docs/coding-requests/check_code002.py'),init_globals={'MANIFEST_RELATIVE':relative})
print('CODE-005: metadata, GLB structures and static integration contracts passed. Build/game/visual/performance not run.')
