# 게임용 월드 리소스 세트 v013

[v012](../WorldSet_v012/README.md)에서 사하, 단우, 라크를 **무기 공격 동작이 들어간 v002**로 바꾼 세트다.

- 게임 코드는 **[매니페스트 v013](world_set_manifest_v013.json)** 하나로 리소스를 읽는다.
- 연결 작업은 [CODE-015](../../../docs/coding-requests/CODE-015_weapon_attacks.md)이다.
- 나머지 34개 항목은 키와 내용이 모두 그대로다.

| 키 | 바뀐 GLB | 새 공격 클립 | 손 무기 노드 | 평소 무기 노드 | 삼각형 / primitive |
|---|---|---|---|---|---:|
| `npc_saha` | `Saha_v002/Exports/hum_npc_saha_v002.glb` | `hum_attack_bow`(25프레임) | `hum_npc_saha_hand_bow_game_v002` | `hum_npc_saha_back_bow_game_v002` | 31,590 / 12 |
| `npc_danwoo` | `Danwoo_v002/Exports/hum_npc_danwoo_v002.glb` | `hum_attack_bow`(25프레임) | `hum_npc_danwoo_hand_bow_game_v002` | `hum_npc_danwoo_back_bow_game_v002` | 31,910 / 12 |
| `npc_rak` | `Rak_v002/Exports/hum_npc_rak_v002.glb` | `hum_attack_dagger`(16프레임) | `hum_npc_rak_hand_dagger_game_v002` | `hum_npc_rak_dagger_hilt_game_v002` | 31,296 / 12 |

- 리소스:
  - [사하 v002](../../Characters/Human/NPC/Saha_v002/README.md)
  - [단우 v002](../../Characters/Human/NPC/Danwoo_v002/README.md)
  - [라크 v002](../../Characters/Human/NPC/Rak_v002/README.md)
- **매니페스트에서 바뀐 것(세 항목):**
  - `clip_map.attack`이 새 클립을 가리킨다.
  - 손 무기와 평소 무기 노드 이름이 `weapon_nodes`에 있다.
  - 나머지 형식은 v012와 같다.

## 다시 만들기

```
blender -b --factory-startup --python tools/blender/make_world_set.py -- Resources/Game/WorldSet_v013/Specifications/world_set_config_v013.json
```
