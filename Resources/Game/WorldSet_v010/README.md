# 게임용 월드 리소스 세트 v010

[v009](../WorldSet_v009/README.md)에 3D NPC 하민과 야영지 관리인을 더한 세트다.

- 게임 코드는 **[매니페스트 v010](world_set_manifest_v010.json)** 하나로 리소스를 읽는다.
- 연결 작업은 [CODE-012](../../../docs/coding-requests/CODE-012_npc_hamin_keeper_3d.md)이다.
- v009의 33개 항목은 키와 내용이 모두 그대로다.

| 새 키 | 대체하는 게임 요소 | 삼각형 | primitive | 키 | 걷기 / 달리기 기준 속도 |
|---|---|---:|---:|---:|---|
| `npc_hamin` | 주민 `NPC_TRADER_A`(이동 상인 하민, 남성) | 26,212 | 10 | 1.74m | 1.15 / 3.0m/s |
| `npc_keeper` | 야영지 관리인(`FirstLevel::keeper`, 주민 아님) | 27,170 | 10 | 1.74m | 1.15 / 3.0m/s(대기만 쓸 예정) |

- 리소스:
  - [하민 v001](../../Characters/Human/NPC/Hamin_v001/README.md)
  - [관리인 v001](../../Characters/Human/NPC/Keeper_v001/README.md)
- **대응 규칙:**
  - 클립 대응, 사망 유지 시점, 실루엣 색, 적용 대상은 각 항목의 `clip_map`, `silhouette`, `replaces`에 있다.
  - 형식, 몸, 클립 속도는 레온·도란·오렌·단우와 같다.

## 다시 만들기

```
blender -b --factory-startup --python tools/blender/make_world_set.py -- Resources/Game/WorldSet_v010/Specifications/world_set_config_v010.json
```
