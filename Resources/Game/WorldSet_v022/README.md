# 게임용 월드 리소스 세트 v022

[v021](../WorldSet_v021/README.md)에 지역 소품 8개와 보물상자 2개를 더한 세트다.

- 게임 코드는 **[매니페스트 v022](world_set_manifest_v022.json)** 하나로 리소스를 읽는다.
- v021의 124개 항목은 키와 내용이 모두 그대로다.

## 새 키

- `region_<fortress_wall|fortress_catapult|seraph_crystal|seraph_shard|marsh_tree|marsh_hut|ember_vent|ember_pillars>`: `use`(`region`), `region`(0~3)
- `chest_closed`, `chest_open`: `use`(`chest`)
- 리소스: [지역 소품·보물상자 v001](../../Environment/Field/RegionProps_v001/README.md)

## 다시 만들기

```
blender -b --factory-startup --python tools/blender/make_world_set.py -- Resources/Game/WorldSet_v022/Specifications/world_set_config_v022.json
```
