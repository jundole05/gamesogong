# 마을 컨셉 소품 v001 — 네 마을, 5종씩 20종

**상태: 제작 완료, 사용자 QC 대기.**

- [마을 컨셉 건물](../VillageBuildings_v001/README.md)과 같은 컨셉으로, 건물 사이 공간을 채울 소품이다.
- 건물 스크립트의 도우미 함수와 재질을 그대로 쓴다([`make_village_props.py`](../../../../tools/blender/make_village_props.py)).
- 게임 배치는 [CODE-019](../../../../docs/coding-requests/CODE-019_village_props.md)이다.

| 마을 | 키 | 소품 | 놓는 곳 | 삼각형 | 크기(폭×깊이, 높이) |
|---|---|---|---|---:|---|
| 솔바람 초소 | `pine_mushrooms` | 이끼 위 붉은 버섯 무리 | 땅 | 356 | 1.3×1.3m, 0.5m |
| | `pine_log_bench` | 그루터기 두 개 위 통나무 의자 | 땅 | 128 | 2.0×0.4m, 0.7m |
| | `pine_vine_lantern` | 덩굴 감긴 기둥과 매달린 종이 등 | 땅 | 436 | 0.7×0.4m, 2.2m |
| | `pine_birdhouse` | 기둥 위 새집 | 땅 | 96 | 0.5×0.4m, 2.3m |
| | `pine_firewood` | 장작 더미와 도끼 꽂힌 그루터기 | 땅 | 392 | 1.9×0.9m, 0.9m |
| 황금들녘 | `amber_reeds` | 갈대와 부들 | 물가 | 440 | 0.9×0.8m, 1.4m |
| | `amber_rowboat` | 노가 걸린 나룻배 | 물 위 | 180 | 1.9×3.0m, 0.5m |
| | `amber_stepping_stones` | 한 줄로 놓인 징검돌 6개 | 얕은 물 | 120 | 1.1×4.1m, 0.1m |
| | `amber_fish_rack` | 생선 말리는 덕대 | 땅 | 268 | 2.0×0.6m, 1.6m |
| | `amber_hay_bales` | 쌓인 건초 더미와 쇠스랑 | 땅 | 168 | 2.4×0.8m, 1.3m |
| 안개나루 | `mist_sailboat` | 돛단배 | 바다 위 | 172 | 1.8×5.2m, 5.0m |
| | `mist_net_rack` | 그물 말리는 틀과 붉은 찌 | 땅 | 460 | 2.6×0.2m, 1.9m |
| | `mist_rope_coils` | 사린 밧줄 두 더미와 통 | 땅 | 1,766 | 1.9×0.8m, 0.6m |
| | `mist_buoys` | 등불 달린 부표 셋(빨강·하양) | 바다 위 | 348 | 2.2×1.2m, 1.2m |
| | `mist_mooring_post` | 밧줄 감긴 계류 말뚝과 갈매기 | 물가 | 418 | 0.4×0.4m, 1.3m |
| 잿불골 | `ember_well` | 지붕 덮인 돌 우물과 두레박 | 땅 | 264 | 2.1×1.7m, 2.7m |
| | `ember_forge` | 화로(빛나는 숯), 굴뚝, 모루, 담금질 통 | 땅 | 206 | 2.5×1.7m, 2.9m |
| | `ember_banner` | 붉은 깃발과 놋쇠 문장 | 땅 | 106 | 1.0×0.5m, 3.6m |
| | `ember_stone_wall` | 엇갈려 쌓은 돌담 한 칸(4m) | 땅 | 384 | 4.1×0.6m, 1.3m |
| | `ember_cart` | 짐 실은 손수레 | 땅 | 228 | 1.6×2.9m, 1.3m |

- **공통:**
  - 움직이지 않는 메시, 앞 +Y, 원점은 바닥 가운데다.
  - primitive는 1~5개다.
- **물 소품:** 배, 부표, 징검돌, 갈대, 계류 말뚝은 원점이 수면(z 0)이고 수면 아래로 0.2~0.6m 내려간다.
- **미리보기**(마을별, 게임 시점):
  - [솔바람 초소](Previews/props_pine_v001.png)
  - [황금들녘](Previews/props_amber_v001.png)
  - [안개나루](Previews/props_mist_v001.png)
  - [잿불골](Previews/props_ember_v001.png)
- 수치: [Specifications/village_props_v001.json](Specifications/village_props_v001.json)

## 다시 만들기

```
blender -b --factory-startup --python tools/blender/make_village_props.py -- C:/GitGit/gamesogong/Resources/Environment/Villages/VillageProps_v001
```

## 남은 QC

- **밧줄 더미:** 밧줄 고리를 관으로 쌓아 소품 중 가장 무겁다(1,766 삼각형). 많이 깔면 줄인다.
- **발광 없음:** 종이 등, 부표 등불, 화로 숯은 밝은 색일 뿐 빛나지 않는다(불투명 셰이더).
