# 게임용 월드 리소스 세트 v017

[v016](../WorldSet_v016/README.md)에 네 마을의 컨셉 소품 20종을 더한 세트다.

- 게임 코드는 **[매니페스트 v017](world_set_manifest_v017.json)** 하나로 리소스를 읽는다.
- 연결 작업은 [CODE-019](../../../docs/coding-requests/CODE-019_village_props.md)이다.
- v016의 68개 항목은 키와 내용이 모두 그대로다.

## 새 키

`prop_<마을>_<소품>` 20개다. 마을마다 5종이다.

- **각 항목의 필드:**
  - `village`(1~4), `theme`, `title`.
  - `placement`: `land`(땅), `water`(물), `shallow water`(얕은 물), `water edge`(물가), `sea`(바다).
  - `bounds_m`, `primitives`(1~5), `triangles`.
- 리소스: [마을 컨셉 소품 v001](../../Environment/Villages/VillageProps_v001/README.md)

## 다시 만들기

```
blender -b --factory-startup --python tools/blender/make_world_set.py -- Resources/Game/WorldSet_v017/Specifications/world_set_config_v017.json
```
