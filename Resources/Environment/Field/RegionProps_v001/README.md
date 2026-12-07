# 지역 소품·보물상자 v001 — 새 지역 4곳에 흩어 둘 소품 8종과 상자 2종

- 지역마다 고유 소품 두 가지와, 모든 지역에 쓰는 보물상자(닫힘·열림)다.
- 마을 건물 스크립트의 도우미 함수와 재질을 그대로 쓴다([`make_region_props.py`](../../../../tools/blender/make_region_props.py)).
- 정적 메시, 앞면 +Y, 원점은 바닥 가운데. 게임 배치는 `WorldSetFieldProps.cpp`, 상자 열기는 `FirstLevelWorld.cpp`.

| 키 | 지역 | 소품 | 삼각형 | 크기(폭×깊이, 높이) |
|---|---|---|---:|---|
| `fortress_wall` | 옛 성채 폐허 | 아치 창이 뚫린 무너진 성벽 한 토막, 흉벽 두 개, 흩어진 돌 | 316 | 4.2×3.0m, 4.1m |
| `fortress_catapult` | 옛 성채 폐허 | 팔이 부러진 투석기, 빠진 바퀴, 돌 탄환 | 396 | 3.4×4.9m, 2.1m |
| `seraph_crystal` | 세라프 추락지 | 돌 받침 위에 솟은 하늘색 수정 무리 | 428 | 2.8×2.7m, 3.6m |
| `seraph_shard` | 세라프 추락지 | 땅에 박힌 선체 판, 떨어진 금빛 고리, 작은 수정 | 364 | 3.9×3.8m, 2.6m |
| `marsh_tree` | 안개 늪지 | 작은 웅덩이에 잠긴 고목과 갈대 | 512 | 4.7×4.4m, 5.5m |
| `marsh_hut` | 안개 늪지 | 기둥 위의 버려진 오두막, 처진 초가지붕, 경사 판자 | 228 | 3.0×3.7m, 3.6m |
| `ember_vent` | 잿불 고원 | 잿빛 바위 더미와 빛나는 분화구 | 512 | 3.8×3.7m, 1.8m |
| `ember_pillars` | 잿불 고원 | 현무암 기둥 무리와 잿불 틈 | 316 | 3.8×5.5m, 4.3m |
| `chest_closed` | 모두 | 쇠띠와 놋쇠 자물쇠가 달린 나무 상자(닫힘) | 132 | 1.0×0.7m, 0.8m |
| `chest_open` | 모두 | 뚜껑이 젖혀지고 금화가 든 상자(열림) | 520 | 1.0×1.0m, 1.1m |

## 다시 만들기

```
blender -b --factory-startup --python tools/blender/make_region_props.py -- Resources/Environment/Field/RegionProps_v001
```

## 미리보기

[10종](Previews/region_props_v001.png)
