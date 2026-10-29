# 마을 컨셉 건물 v002 — 디테일을 높인 12개

**상태: 제작 완료, 사용자 QC 대기.**

- [v001](../VillageBuildings_v001/README.md)과 모양·크기·배치 기준이 같다.
- 가까이서 봐도 상자처럼 보이지 않게 세부를 더했다.
- 같은 스크립트에 `detail` 옵션을 주어 만든다.
  - 옵션 없이 실행하면 v001이 그대로 나온다. v001 12개를 다시 만들어 GLB가 바이트까지 같음을 확인했다.
- 교체 작업은 [CODE-020](../../../../docs/coding-requests/CODE-020_building_detail.md)이다.

## 더한 세부

| 부위 | 내용 |
|---|---|
| 지붕 | 슬레이트·기와·파란 지붕은 경사를 따라 줄 단(段)을 놓았다. 초가는 두 배 두께 지붕에 굵은 이엉 줄을 엇갈려 놓았다. 용마루 덮개를 얹고, 처마 끝에 두꺼운 처마판을 둘렀다 |
| 창 | 창틀 네 변, 십자 창살, 쇠 띠를 두른 양쪽 덧문, 넓은 창턱 |
| 문 | 양옆 문틀 기둥, 쇠 경첩 띠 두 줄, 놋쇠 손잡이, 땅에 닿는 문 앞의 돌 디딤판 |
| 벽 모서리 | 돌·회벽은 길고 짧게 엇갈린 귓돌, 나무 벽은 모서리 기둥 |
| 벽 아래 | 땅에 닿는 벽은 돌띠(나무 벽은 받침판) |

- **작업 중 고친 것:** 용마루가 앞뒤 방향인 지붕(좁고 높은 집, 보트 창고)은 면 방향이 아래를 향해, 지붕 두께가 기와 줄을 덮었다. 디테일 버전에서만 면이 위를 향하게 맞췄다.
- **바뀌지 않은 것:**
  - 나무 마루·다리·큰 나무 신전처럼 벽이 없는 부분은 거의 그대로다.
  - 큰 나무 신전은 v001과 같다.

## 결과

| 키 | 삼각형(v001 → v002) | primitive | 크기 변화 |
|---|---|---:|---|
| `pine_house_a` | 1,320 → 1,800 | 7 | 없음 |
| `pine_house_b` | 2,072 → 2,268 | 5 | 없음 |
| `pine_landmark` | 2,348 → 2,348 | 5 | 없음 |
| `amber_house_a` | 544 → 1,240 | 6 | 높이 +0.2m(초가 두께) |
| `amber_house_b` | 600 → 868 | 2 | 높이 +0.1m |
| `amber_landmark` | 1,036 → 1,804 | 7 | 높이 +0.2m |
| `mist_house_a` | 232 → 1,120 | 9 | 없음 |
| `mist_house_b` | 268 → 1,052 | 4 | 높이 +0.1m |
| `mist_landmark` | 1,538 → 1,954 | 8 | 없음 |
| `ember_house_a` | 384 → 2,232 | 7 | 없음 |
| `ember_house_b` | 346 → 2,278 | 7 | 없음 |
| `ember_landmark` | 860 → 2,776 | 7 | 없음 |

- 바닥 크기는 0.1m 안에서 같다. 그래서 건물 자리를 다시 잡을 필요가 없다.
- **미리보기**(마을별, 행: 집 A·집 B·상징 / 열: 게임 시점·정면):
  - [솔바람 초소](Previews/village_pine_v002.png)
  - [황금들녘](Previews/village_amber_v002.png)
  - [안개나루](Previews/village_mist_v002.png)
  - [잿불골](Previews/village_ember_v002.png)

## 다시 만들기

```
blender -b --factory-startup --python tools/blender/make_village_buildings.py -- C:/GitGit/gamesogong/Resources/Environment/Villages/VillageBuildings_v002 detail
```
