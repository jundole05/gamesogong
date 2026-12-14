# 게임용 월드 리소스 세트 v026

[v025](../WorldSet_v025/README.md)의 바닥 장비를 새 장비 54개로 바꾼 세트다.

- 게임 코드는 **[매니페스트 v026](world_set_manifest_v026.json)** 하나로 리소스를 읽는다.
- 장비가 아닌 116개 항목은 v025와 같다.
- `loot_weapon_*`, `loot_armor_*`: 여섯 계열 × 4등급과 전설(`king`, `shadow`, `ember`, 등급 5).
  모델은 [Items_v002](../../UI/Items_v002/README.md)에 있다.

## 다시 만들기

```
blender -b --factory-startup --python tools/blender/make_world_set.py -- Resources/Game/WorldSet_v026/Specifications/world_set_config_v026.json
```
