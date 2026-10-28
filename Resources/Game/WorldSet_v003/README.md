# 게임용 월드 리소스 세트 v003

[v002](../WorldSet_v002/README.md)에 [게임 소품 v002](../../Environment/GameProps_v002/README.md)를 더한 세트다. v002에서 더한 것은 물가 경사, 갈대, 약초 표식, 세라프 잔해, 축제 등불, 침엽수다. 게임 코드는 **[매니페스트 v003](world_set_manifest_v003.json)** 하나로 리소스 경로, 크기, 재질, 클립과 게임 대응 정보를 읽는다. 연결 작업은 [CODE-004](../../../docs/coding-requests/CODE-004_shore_herb_relic_lantern_conifer.md)다.

v002의 항목은 키와 GLB가 모두 그대로다.

| 새 키 | 대체하는 게임 요소 | 삼각형 |
|---|---|---:|
| `herb_marker` | 약초 표식 | 944 |
| `seraph_relic` | 세라프 잔해 | 456 |
| `festival_lanterns` | 축제 등불(첫 마을 집 앞) | 776 |
| `shore_edge_a` / `shore_edge_b` / `shore_corner_out` / `shore_corner_in` | 물가 경사(물 타일 4분의 1 조각) | 188 / 188 / 128 / 128 |
| `reed_clump` | 물가 갈대 | 162 |
| `tree_conifer` | 솔바람 초소 주변 나무 타일 | 710 |

배치 규칙은 매니페스트의 `notes`, `tint_material`, `glow_anchor_m`, `light_anchors_m`, `scale_range`, `density_per_edge_quarter`에 있다. 물가 조각을 고르는 표는 CODE-004에 있다.

## 다시 만들기

```
blender -b --factory-startup --python tools/blender/make_world_set.py -- Resources/Game/WorldSet_v003/Specifications/world_set_config_v003.json
```
