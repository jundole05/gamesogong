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
