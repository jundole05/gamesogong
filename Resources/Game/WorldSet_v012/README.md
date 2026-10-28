# 게임용 월드 리소스 세트 v012

[v011](../WorldSet_v011/README.md)에 3D NPC 나리를 더한 세트다.

- 이름 있는 인물 11명의 3D 리소스가 이 세트로 모두 갖춰진다.
- 게임 코드는 **[매니페스트 v012](world_set_manifest_v012.json)** 하나로 리소스를 읽는다.
- 연결 작업은 [CODE-014](../../../docs/coding-requests/CODE-014_npc_nari_3d.md)이다.
- v011의 36개 항목은 키와 내용이 모두 그대로다.

| 새 키 | 대체하는 게임 요소 | 삼각형 | primitive | 키 | 걷기 / 달리기 기준 속도 |
|---|---|---:|---:|---:|---|
| `npc_nari` | 주민 `NPC_NARI`(광장의 아이 나리, 여자아이) | 25,613 | 8 | 1.33m | 0.87 / 2.27m/s |

- 리소스: [나리 v001](../../Characters/Human/NPC/Nari_v001/README.md)
- **대응 규칙:**
  - 클립 대응, 사망 유지 시점, 실루엣 색, 적용 대상은 각 항목의 `clip_map`, `silhouette`, `replaces`에 있다.
  - 아이 몸은 여성 키트를 0.79배로 줄인 것이다. 뼈 이름과 클립 이름은 같고, 뼈 길이와 클립 이동 값만 작다.

## 다시 만들기

```
blender -b --factory-startup --python tools/blender/make_world_set.py -- Resources/Game/WorldSet_v012/Specifications/world_set_config_v012.json
```
