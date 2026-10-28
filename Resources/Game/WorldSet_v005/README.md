# 게임용 월드 리소스 세트 v005

[v004](../WorldSet_v004/README.md)에 3D NPC 예나와 레온을 더한 세트다. 게임 코드는 **[매니페스트 v005](world_set_manifest_v005.json)** 하나로 리소스를 읽는다. 연결 작업은 [CODE-007](../../../docs/coding-requests/CODE-007_npc_yena_leon_3d.md)이다.

v004의 27개 항목(미라 포함)은 키와 내용이 모두 그대로다.

| 새 키 | 대체하는 게임 요소 | 삼각형 | primitive | 키 | 걷기 / 달리기 기준 속도 |
|---|---|---:|---:|---:|---|
| `npc_yena` | 주민 `NPC_YENA`(치료사 예나, 여성) | 25,976 | 10 | 1.65m | 1.10 / 2.87m/s |
| `npc_leon` | 주민 `NPC_LEON`(조사관 레온, 남성) | 27,810 | 10 | 1.74m | 1.15 / 3.0m/s |

- 리소스:
  - [예나 v001](../../Characters/Human/NPC/Yena_v001/README.md)
  - [레온 v001](../../Characters/Human/NPC/Leon_v001/README.md)
- **대응 규칙:** 클립 대응, 사망 유지 시점, 실루엣 색, 적용 대상은 각 항목의 `clip_map`, `silhouette`, `replaces`에 있다. 형식은 미라와 같다.

## 다시 만들기

```
blender -b --factory-startup --python tools/blender/make_world_set.py -- Resources/Game/WorldSet_v005/Specifications/world_set_config_v005.json
```
