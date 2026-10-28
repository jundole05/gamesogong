# 게임용 월드 리소스 세트 v011

[v010](../WorldSet_v010/README.md)에 3D NPC 라크를 더한 세트다.

- 게임 코드는 **[매니페스트 v011](world_set_manifest_v011.json)** 하나로 리소스를 읽는다.
- 연결 작업은 [CODE-013](../../../docs/coding-requests/CODE-013_npc_rak_3d.md)이다.
- v010의 35개 항목은 키와 내용이 모두 그대로다.

| 새 키 | 대체하는 게임 요소 | 삼각형 | primitive | 키 | 걷기 / 달리기 기준 속도 |
|---|---|---:|---:|---:|---|
| `npc_rak` | 주민 `NPC_RAIDER_A`(약탈자 라크, 남성) | 31,016 | 10 | 1.74m | 1.15 / 3.0m/s |

- 리소스: [라크 v001](../../Characters/Human/NPC/Rak_v001/README.md)
- **대응 규칙:**
  - 클립 대응, 사망 유지 시점, 실루엣 색, 적용 대상은 각 항목의 `clip_map`, `silhouette`, `replaces`에 있다.
  - 형식, 몸, 클립 속도는 다른 남성 NPC와 같다.

## 다시 만들기

```
blender -b --factory-startup --python tools/blender/make_world_set.py -- Resources/Game/WorldSet_v011/Specifications/world_set_config_v011.json
```
