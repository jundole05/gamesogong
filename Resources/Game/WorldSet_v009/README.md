# 게임용 월드 리소스 세트 v009

[v008](../WorldSet_v008/README.md)에 3D NPC 단우를 더한 세트다.

- 게임 코드는 **[매니페스트 v009](world_set_manifest_v009.json)** 하나로 리소스를 읽는다.
- 연결 작업은 [CODE-011](../../../docs/coding-requests/CODE-011_npc_danwoo_3d.md)이다.
- v008의 32개 항목(미라, 예나, 레온, 도란, 오렌, 사하 포함)은 키와 내용이 모두 그대로다.

| 새 키 | 대체하는 게임 요소 | 삼각형 | primitive | 키 | 걷기 / 달리기 기준 속도 |
|---|---|---:|---:|---:|---|
| `npc_danwoo` | 주민 `NPC_HUNTER_A`(사냥꾼 단우, 남성) | 31,490 | 10 | 1.76m(모자 포함) | 1.15 / 3.0m/s |

- 리소스: [단우 v001](../../Characters/Human/NPC/Danwoo_v001/README.md)
- **대응 규칙:**
  - 클립 대응, 사망 유지 시점, 실루엣 색, 적용 대상은 각 항목의 `clip_map`, `silhouette`, `replaces`에 있다.
  - 형식, 몸, 클립 속도는 레온·도란·오렌과 같다.

## 다시 만들기

```
blender -b --factory-startup --python tools/blender/make_world_set.py -- Resources/Game/WorldSet_v009/Specifications/world_set_config_v009.json
```
