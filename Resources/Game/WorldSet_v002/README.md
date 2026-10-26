# 게임용 월드 리소스 세트 v002

[v001](../WorldSet_v001/README.md)에 [게임 소품 v001](../../Environment/GameProps_v001/README.md)(풀밭 지면, 다리, 야영지 천막·모닥불, 전리품)을 더한 세트다. 게임 코드는 **[매니페스트 v002](world_set_manifest_v002.json)** 하나로 리소스 경로·크기·재질·클립과 게임 대응 정보를 읽는다. 연결 작업은 [CODE-002](../../../docs/coding-requests/CODE-002_world_set_in_game.md)다.

v001의 항목(플레이어, 늑대, 나무, 바위, 풀, 흙 지면, 오두막 4×4·4×6)은 그대로이고, GLB도 v001과 원본 위치를 그대로 참조한다.

| 키 | 대체하는 게임 요소 | 삼각형 | primitive |
|---|---|---:|---:|
| `player_adult_sword` | 플레이어 | 31,634 | 7 |
| `wolf` | 몬스터 3종 | 5,808 | 1 |
| `tree_broadleaf` | 나무 타일 | 5,932 | 2 |
| `rock_fieldstone` | 바위 타일 | 524 | 1 |
| `grass_clump` | 풀 장식 | 120 | 1 |
| `soil_tile_2m` | 길 지면 재질 | 2 | 1 |
| **`grass_ground_2m`** | **풀밭 지면 재질** | 2 | 1 |
| `cottage_4x4` / `cottage_4x6` | 마을 건물 | 20,052 / 26,168 | 5 |
| **`bridge_deck_1m`** / **`bridge_rail_1m`** | **다리 타일 / 물 쪽 난간** | 72 / 36 | 1 |
| **`camp_tent`** | **야영지 천막** | 295 | 3 |
| **`campfire`** | **모닥불(기존 불꽃 유지)** | 754 | 3 |
| **`loot_coin_pile`** / **`loot_potion`** / **`loot_armour`** / **`loot_weapon`** | **금화·물약·갑옷·무기 전리품** | 360 / 188 / 396 / 1,384 | 1 / 2 / 2 / 1 |

각 항목의 배치 규칙(다리 회전·난간 위치, 불꽃 기준점, 전리품 표시 배율, 등급 색, 크기·회전 범위 등)은 매니페스트의 `notes`·`display_scale`·`flame_anchor_m` 등에 있다.

## 다시 만들기

```
blender -b --factory-startup --python tools/blender/make_world_set.py -- Resources/Game/WorldSet_v002/Specifications/world_set_config_v002.json
```

게임 화면 목업: [줌 1.0](../../../docs/images/world_pass_mockup_v2_zoom100.png), [줌 1.5](../../../docs/images/world_pass_mockup_v2_zoom150.png).
