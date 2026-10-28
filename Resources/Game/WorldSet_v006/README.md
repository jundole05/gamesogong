# 게임용 월드 리소스 세트 v006

[v005](../WorldSet_v005/README.md)에 3D NPC 도란을 더한 세트다.

- 게임 코드는 **[매니페스트 v006](world_set_manifest_v006.json)** 하나로 리소스를 읽는다.
- 연결 작업은 [CODE-008](../../../docs/coding-requests/CODE-008_npc_doran_3d.md)이다.
- v005의 29개 항목(미라, 예나, 레온 포함)은 키와 내용이 모두 그대로다.

| 새 키 | 대체하는 게임 요소 | 삼각형 | primitive | 키 | 걷기 / 달리기 기준 속도 |
|---|---|---:|---:|---:|---|
| `npc_doran` | 주민 `NPC_DORAN`(빵집 주인 도란, 남성) | 31,930 | 10 | 1.80m(모자 포함) | 1.15 / 3.0m/s |

- 리소스: [도란 v001](../../Characters/Human/NPC/Doran_v001/README.md)
- **대응 규칙:**
  - 클립 대응, 사망 유지 시점, 실루엣 색, 적용 대상은 각 항목의 `clip_map`, `silhouette`, `replaces`에 있다.
  - 형식은 레온과 같고, 몸과 클립 속도도 레온과 같다.

## 다시 만들기

```
blender -b --factory-startup --python tools/blender/make_world_set.py -- Resources/Game/WorldSet_v006/Specifications/world_set_config_v006.json
```
