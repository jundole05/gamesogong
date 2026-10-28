# 게임 소품 v002 — 물가·약초 표식·세라프 잔해·축제 등불·침엽수

**상태: 제작 완료, 사용자 QC 대기.** [v001](../GameProps_v001/README.md)에 이어, 월드에 남은 2D 요소를 3D로 바꾸기 위한 소품을 처음부터 게임용으로 만들었다. 게임 연결 정보는 [월드 세트 v003 매니페스트](../../Game/WorldSet_v003/world_set_manifest_v003.json)에 있고, 코드 연결 요청은 [CODE-004](../../../docs/coding-requests/CODE-004_shore_herb_relic_lantern_conifer.md)다.

## 리소스

| 파일 | 대체하는 게임 요소 | 삼각형 | 크기(가로×앞뒤×높이 m) |
|---|---|---:|---|
| `herb_marker_v001` | 약초 표식: 말뚝·천 띠·돌무더기·약초 5포기 | 944 | 약 1.0×1.0×1.1 |
| `seraph_relic_v001` | 세라프 잔해: 깨진 받침·기둥·돌 날개·쓰러진 기둥 토막·수정 | 456 | 약 2.6×2.4×1.9 |
| `festival_lantern_poles_v001` | 축제 등불: 기둥 2개(3m 간격)·처진 줄·종이 등불 3개 | 776 | 3.1×0.2×2.6 |
| `shore_edge_a_v001` / `shore_edge_b_v001` | 물가 경사, 곧은 물가(육지가 로컬 -Z / -X 쪽) | 188 / 188 | 0.5×0.5 |
| `shore_corner_out_v001` | 물가 경사, 두 변이 육지인 모서리 | 128 | 0.5×0.5 |
| `shore_corner_in_v001` | 물가 경사, 대각선만 육지인 모서리 | 128 | 0.5×0.5 |
| `reed_clump_v001` | 물가 갈대·부들 | 162 | 약 0.5×0.5×1.1 |
| `tree_conifer_v001` | 솔바람 초소 주변 나무 타일(침엽수) | 710 | 3.2×3.2×6.5 |

정확한 수치와 앵커는 [Specifications/game_props_stats_v002.json](Specifications/game_props_stats_v002.json)에 있다.

- **축과 원점:** Blender는 Z-up에 정면 +Y, GLB는 Y-up에 정면 -Z다. 원점은 지면이다.
- **약초 표식:** 천 띠 재질 `game_marker_cloth_v002`가 색을 곱하는 재질이다. 게임의 길 상태 색을 곱한다. 빛 기준점은 GLB (0.05, 0.84, 0.05)다.
- **세라프 잔해:** 날개가 게임 카메라 쪽(+X+Y)을 보게 만들었으므로 회전하지 않는다. 푸른 빛 기준점은 수정 무더기, GLB (0.3, 0.45, -0.2)다.
- **축제 등불:** 기둥이 로컬 X축으로 3m 떨어져 있다. 집의 문 쪽 앞에 집과 같은 방향으로 세운다. 등불 세 개의 빛 기준점은 매니페스트 `light_anchors_m`에 있다.
- **물가 경사:** 물 타일 하나를 4등분한 0.5m 조각이다.
  - 원점은 물 타일 중심이고, yaw 0일 때 GLB x, z ∈ [-0.5, 0] 칸을 덮는다.
  - 육지 쪽 변에서 높이 0으로 시작해, 물 안쪽 0.16m까지 -0.035m의 진흙 단을 이루고 0.42m에서 -0.16m까지 내려간다.
  - 조각끼리, 그리고 육지와 높이차 없이 이어진다.
  - 고르는 규칙과 yaw 표는 CODE-004 2.1절에 있다.
- **갈대:** 밑동이 원점보다 0.1m 아래에서 시작해 얕은 물속에 선다.
- **침엽수:** 솔잎 재질 `game_pine_needles_v002`(양면)과 껍질 `game_pine_bark_v002`로 되어 있다. 가림 반투명은 솔잎 재질에만 적용한다.

## 재질

[tools/blender/game_materials.py](../../../tools/blender/game_materials.py)의 `LIBRARY_V002`에 이음매 없는 텍스처 5종을 더했다. v001 텍스처는 바꾸지 않았다. 나무판과 돌은 v001과 같은 시드로 다시 만들어 v002 이름으로 넣었다.

| 재질 | 반복 크기 | 용도 |
|---|---:|---|
| 물가 진흙 `shore` | 1m | 물가 경사 |
| 솔잎 `pine_needles` | 1m | 침엽수 잎 |
| 소나무 껍질 `pine_bark` | 1m | 침엽수 줄기 |
| 잔해 석재 `relic_stone` | 1m | 세라프 잔해 |
| 등불 종이 `lantern_paper` | 0.5m | 등불 |

천 띠, 약초 잎과 꽃, 수정, 술, 갈대, 부들, 밧줄은 상수 PBR 재질이다.

## 미리보기

- [소품 확대](Previews/game_props_closeups_v002.png): 게임 각도로 렌더했다.
  - 위 줄: 등불, 약초 표식, 갈대, 세라프 잔해
  - 가운데 줄: 물가 조각 4종
  - 아래 줄: 침엽수
- [게임 화면 목업 줌 1.0](../../../docs/images/world_props_v002_mockup_zoom100.png), [줌 1.5](../../../docs/images/world_props_v002_mockup_zoom150.png):
  - 굽은 개울과 연못에 **CODE-004의 4분의 1 조각 규칙을 그대로 적용해** 물가를 만들었다.
  - 그 밖에 갈대, 등불을 세운 오두막, 약초 표식, 세라프 잔해, 침엽수 숲을 게임 카메라와 실제 크기로 배치했다.

Blender 5.2.2 LTS와 Cycles CPU로 실제 메시를 렌더했다. 물은 단순한 평면 재질이고, 게임에서는 기존 물결 셰이더를 쓴다. 게임 화면이나 성능 측정 결과가 아니다.

## 다시 만들기

```
blender -b --factory-startup --python tools/blender/make_game_props_v002.py -- C:/GitGit/gamesogong/Resources/Environment/GameProps_v002
blender -b --factory-startup --python tools/blender/render_props_preview_v002.py -- C:/GitGit/gamesogong/Resources/Environment/GameProps_v002 C:/GitGit/gamesogong/docs/images
```

미리보기 스크립트는 절대 경로를 넘겨야 한다. 원본은 [Parts/game_props_v002.blend](Parts/game_props_v002.blend)이다.

## 남은 QC

- 모든 텍스처가 절차 생성이라, 손으로 그린 질감보다 단순하다.
- 세라프 잔해의 날개는 판 모양 깃털이다. 확대 검수 대상이다.
- 침엽수 가지는 별 모양 치마를 겹친 방식이다. 가까이서 보면 단순하다.
- 물가는 타일 단위 계단 모양을 그대로 따른다. 모서리 조각으로 각만 둥글게 했다.
- 작은 활엽수 변형은 이번 세트에 넣지 않았다.
