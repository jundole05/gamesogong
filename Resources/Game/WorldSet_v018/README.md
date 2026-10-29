# 게임용 월드 리소스 세트 v018

[v017](../WorldSet_v017/README.md)에서 네 마을 컨셉 건물 12개를 **디테일을 높인 v002**로 바꾼 세트다.

- 게임 코드는 **[매니페스트 v018](world_set_manifest_v018.json)** 하나로 리소스를 읽는다.
- 교체 작업은 [CODE-020](../../../docs/coding-requests/CODE-020_building_detail.md)이다.
- **바뀐 것:** `bld_*` 12개 항목의 GLB 경로(`VillageBuildings_v002/Exports/bld_<키>_v002.glb`)와, 그에 따라 다시 잰 `triangles`·`primitives`·`bounds_m`.
- **그대로인 것:** 키 이름과 `village`·`theme`·`role`·`title` 필드, 나머지 76개 항목.
- 바닥 크기는 0.1m 안에서 같고, 높이는 초가 지붕 건물이 최대 0.2m 높아졌다.
- 리소스: [마을 컨셉 건물 v002](../../Environment/Villages/VillageBuildings_v002/README.md)

## 다시 만들기

```
blender -b --factory-startup --python tools/blender/make_world_set.py -- Resources/Game/WorldSet_v018/Specifications/world_set_config_v018.json
```
