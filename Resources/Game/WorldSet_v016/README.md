# 게임용 월드 리소스 세트 v016

[v015](../WorldSet_v015/README.md)에 네 마을의 컨셉 건물 12개를 더한 세트다.

- 게임 코드는 **[매니페스트 v016](world_set_manifest_v016.json)** 하나로 리소스를 읽는다.
- 연결 작업은 [CODE-018](../../../docs/coding-requests/CODE-018_villages_trees_npc_spacing.md)이다.
- v015의 56개 항목은 키와 내용이 모두 그대로다.

## 새 키

`bld_<마을>_<house_a|house_b|landmark>` 12개다.

| 마을(`village`) | 컨셉(`theme`) | 키 |
|---|---|---|
| 1 솔바람 초소 | nature | `bld_pine_house_a`, `bld_pine_house_b`, `bld_pine_landmark` |
| 2 황금들녘 | lake | `bld_amber_house_a`, `bld_amber_house_b`, `bld_amber_landmark` |
| 3 안개나루 | harbour | `bld_mist_house_a`, `bld_mist_house_b`, `bld_mist_landmark` |
| 4 잿불골 | medieval | `bld_ember_house_a`, `bld_ember_house_b`, `bld_ember_landmark` |

- **각 항목의 필드:**
  - `village`, `theme`, `role`(house / landmark), `title`.
  - `bounds_m`(바닥 크기와 높이), `primitives`, `triangles`.
- **물가 배치:** 물 위나 물가에 둘 건물은 `notes`에 기둥이 땅 아래로 내려간다고 적었다.
- 리소스: [마을 컨셉 건물 v001](../../Environment/Villages/VillageBuildings_v001/README.md)

## 다시 만들기

```
blender -b --factory-startup --python tools/blender/make_world_set.py -- Resources/Game/WorldSet_v016/Specifications/world_set_config_v016.json
```
