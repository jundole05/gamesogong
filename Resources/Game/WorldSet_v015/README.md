# 게임용 월드 리소스 세트 v015

[v014](../WorldSet_v014/README.md)에 적 모델 세 개를 더한 세트다.

- 게임 코드는 **[매니페스트 v015](world_set_manifest_v015.json)** 하나로 리소스를 읽는다.
- 연결 작업은 [CODE-017](../../../docs/coding-requests/CODE-017_enemy_models.md)이다.
- v014의 53개 항목은 키와 내용이 모두 그대로다. `wolf`도 그대로 남아 있다.

| 새 키 | 적 종류 | 뼈 / 클립 | 삼각형 / primitive | 크기 | 게임 배율 |
|---|---|---|---|---|---:|
| `enemy_slime` | 0 슬라임 | 자체 7 / `slime_*` 5개 | 1,344 / 3 | 폭 0.64m, 높이 0.46m | 1.0 |
| `enemy_shadow` | 1 그림자 | 늑대 33 / `canine_*` 6개 | 10,224 / 3 | 길이 2.58m, 높이 1.14m | 1.0 |
| `enemy_brute` | 2 큰 그림자 | 늑대 33 / `canine_*` 6개 | 6,614 / 3 | 길이 2.30m, 높이 1.14m | 1.22 |

- 각 항목에 `enemy_kind`(종류 번호, 배율, 색 곱 1.0)와 `clip_map`이 있다.
- 그림자 둘은 늑대와 같은 `clip_map`(물기 닿는 시점 0.4333초, 사망 유지 1.4초)이다.
- 리소스:
  - [슬라임 v001](../../Creatures/Slime/Slime_v001/README.md)
  - [그림자 적 v001](../../Creatures/Shadow/README.md)

## 다시 만들기

```
blender -b --factory-startup --python tools/blender/make_world_set.py -- Resources/Game/WorldSet_v015/Specifications/world_set_config_v015.json
```
