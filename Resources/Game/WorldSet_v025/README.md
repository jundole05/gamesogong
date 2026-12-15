# 게임용 월드 리소스 세트 v025

[v024](../WorldSet_v024/README.md)에 필드 보스 모델 세 개를 더한 세트다.

- 게임 코드는 **[매니페스트 v025](world_set_manifest_v025.json)** 하나로 리소스를 읽는다.
- v024의 137개 항목은 키와 내용이 모두 그대로다.

## 새 키

| 키 | 종류 번호 | 배율 | 뼈대와 동작 |
|---|---|---|---|
| `boss_slime_king` | 3 | 3.6 | 슬라임과 같음 |
| `boss_shadow_lord` | 4 | 1.9 | 늑대와 같음 |
| `boss_brute_lord` | 5 | 2.0 | 늑대와 같음 |

모델은 `tools/blender/make_slime.py`(`king`)와 `make_shadow_beasts.py`(`shadow_lord`, `brute_lord`)로 만든다.

## 다시 만들기

```
blender -b --factory-startup --python tools/blender/make_world_set.py -- Resources/Game/WorldSet_v025/Specifications/world_set_config_v025.json
```
