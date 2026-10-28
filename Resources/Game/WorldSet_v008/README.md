# 게임용 월드 리소스 세트 v008

[v007](../WorldSet_v007/README.md)에 3D NPC 사하를 더한 세트다.

- 게임 코드는 **[매니페스트 v008](world_set_manifest_v008.json)** 하나로 리소스를 읽는다.
- 연결 작업은 [CODE-010](../../../docs/coding-requests/CODE-010_npc_saha_3d.md)이다.
- v007의 31개 항목(미라, 예나, 레온, 도란, 오렌 포함)은 키와 내용이 모두 그대로다.

| 새 키 | 대체하는 게임 요소 | 삼각형 | primitive | 키 | 걷기 / 달리기 기준 속도 |
|---|---|---:|---:|---:|---|
| `npc_saha` | 주민 `NPC_SAHA`(바르카 길잡이 사하, 여성) | 31,170 | 10 | 1.74m(모자 포함) | 1.10 / 2.87m/s |

- 리소스: [사하 v001](../../Characters/Human/NPC/Saha_v001/README.md)
- **대응 규칙:**
  - 클립 대응, 사망 유지 시점, 실루엣 색, 적용 대상은 각 항목의 `clip_map`, `silhouette`, `replaces`에 있다.
  - 형식, 몸, 클립 속도는 미라·예나(여성 키트)와 같다.

## 다시 만들기

```
blender -b --factory-startup --python tools/blender/make_world_set.py -- Resources/Game/WorldSet_v008/Specifications/world_set_config_v008.json
```
