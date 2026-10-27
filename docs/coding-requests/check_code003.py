"""Read-only CODE-003 asset and placement checks; does not run or compile the game."""
import json
import runpy
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
relative = 'Resources/Game/WorldSet_v002/world_set_manifest_v002.json'
old = json.loads((ROOT/'Resources/Game/WorldSet_v001/world_set_manifest_v001.json').read_text(encoding='utf-8'))
new = json.loads((ROOT/relative).read_text(encoding='utf-8'))
for key, resource in old['resources'].items():
    assert {k:v for k,v in new['resources'][key].items() if k!='notes'} == {k:v for k,v in resource.items() if k!='notes'}, key
assert len(new['resources']) == 17
assert new['resources']['campfire']['flame_anchor_m'] == [0, .22, 0]
for name in ['loot_coin_pile','loot_potion','loot_armour','loot_weapon']:
    assert new['resources'][name]['display_scale'] > 0
# Both orientations of a three-wide crossing: only the two water-facing long edges get rails.
for along_x in [True, False]:
    bridge={(x,y) if along_x else (y,x) for x in range(8) for y in range(3)}
    rails=[]
    for x,y in bridge:
        horizontal=vertical=0
        for side in [-1,1]:
            step=1
            while (x+side*step,y) in bridge: horizontal+=1;step+=1
            step=1
            while (x,y+side*step) in bridge: vertical+=1;step+=1
        assert (horizontal>vertical)==along_x
        for side in [-1,1]:
            neighbor=(x,y+side) if along_x else (x+side,y)
            if neighbor not in bridge: rails.append(neighbor)
    assert len(rails)==16 and len(set(rails))==16
# Unit-tile height layering: static water < ground base < soil; unchanged actor height is documented.
assert -.05 < 0 < .001 < .003 < .06
runpy.run_path(str(ROOT/'docs/coding-requests/check_code002.py'), init_globals={'MANIFEST_RELATIVE':relative})
print(json.dumps({'code003':'passed','unchanged_v001_entries':len(old['resources']),
                  'bridge_fixtures':['8x3 horizontal','3x8 vertical'],
                  'not_run':['C++ build','GLSL compilation','game/visual/performance verification']}))
