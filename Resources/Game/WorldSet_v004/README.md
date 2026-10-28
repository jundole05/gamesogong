# 게임용 월드 리소스 세트 v004

[v003](../WorldSet_v003/README.md)에 첫 3D NPC인 [미라 v002](../../Characters/Human/NPC/Mira_v002/README.md)를 더한 세트다. 게임 코드는 **[매니페스트 v004](world_set_manifest_v004.json)** 하나로 리소스를 읽는다. 연결 작업은 [CODE-005](../../../docs/coding-requests/CODE-005_npc_mira_3d.md)다.

v003의 항목은 키와 GLB가 모두 그대로다.

| 새 키 | 대체하는 게임 요소 | 삼각형 | primitive |
|---|---|---:|---:|
| `npc_mira` | 주민 `NPC_MIRA`(여울목 촌장) | 26,354 | 10 |

- **클립:** 클립 이름은 플레이어와 같다. 기준 속도는 여성 체형에 맞춘 값이다(걷기 1.10m/s, 달리기 2.87m/s).
- **대응 규칙:** 클립 대응, 사망 유지 시점, 실루엣 색, 적용 대상(`NPC_MIRA` 한 명)은 매니페스트의 `clip_map`, `silhouette`, `replaces`에 있다.

## 다시 만들기

```
blender -b --factory-startup --python tools/blender/make_world_set.py -- Resources/Game/WorldSet_v004/Specifications/world_set_config_v004.json
```
