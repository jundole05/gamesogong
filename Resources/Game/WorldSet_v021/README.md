# 게임용 월드 리소스 세트 v021

[v020](../WorldSet_v020/README.md)에 지역 표지물 4개를 더한 세트다.

- 게임 코드는 **[매니페스트 v021](world_set_manifest_v021.json)** 하나로 리소스를 읽는다.
- v020의 120개 항목은 키와 내용이 모두 그대로다.

## 새 키

`landmark_old_fortress`, `landmark_seraph_fall`, `landmark_mist_marsh`, `landmark_ember_highland`

- **각 항목의 필드:** `use`(`landmark`), `region`(0~3, `RegionDefinitions` 순서), `region_id`.
- 리소스: [지역 표지물 v001](../../Environment/Field/RegionLandmarks_v001/README.md)

## 다시 만들기

```
blender -b --factory-startup --python tools/blender/make_world_set.py -- Resources/Game/WorldSet_v021/Specifications/world_set_config_v021.json
```
