# 게임용 월드 리소스 세트 v014

[v013](../WorldSet_v013/README.md)에 다른 마을 일반 주민 변형 16개를 더한 세트다.

- 게임 코드는 **[매니페스트 v014](world_set_manifest_v014.json)** 하나로 리소스를 읽는다.
- 연결 작업은 [CODE-016](../../../docs/coding-requests/CODE-016_resident_variants.md)이다.
- v013의 37개 항목은 키와 내용이 모두 그대로다.

## 새 키

`res_<직업>_<a|b>` 16개다.

| 직업(`profession`) | 변형 a | 변형 b |
|---|---|---|
| Mayor | `res_mayor_a`(여성) | `res_mayor_b`(남성) |
| Investigator | `res_investigator_a`(남성) | `res_investigator_b`(여성) |
| Healer | `res_healer_a`(여성) | `res_healer_b`(남성) |
| Merchant | `res_merchant_a`(여성) | `res_merchant_b`(남성) |
| Hunter | `res_hunter_a`(남성, 활) | `res_hunter_b`(여성, 활) |
| Artisan | `res_artisan_a`(남성) | `res_artisan_b`(여성) |
| Raider | `res_raider_a`(남성, 단검) | `res_raider_b`(여성, 단검) |
| Child | `res_child_a`(남자아이) | `res_child_b`(여자아이) |

각 항목에 더한 필드:
- `profession`: 게임의 `Profession` 이름.
- `variant`: `a` 또는 `b`.
- `clip_map`: 몸에 맞는 걷기·달리기 속도.
  - 사냥꾼·약탈자는 `attack`이 무기 클립이고, `weapon_nodes`가 있다.
  - 아이에는 `attack`이 없다.

- 리소스: [일반 주민 변형 v001](../../Characters/Human/NPC/Residents_v001/README.md)

## 다시 만들기

```
blender -b --factory-startup --python tools/blender/make_world_set.py -- Resources/Game/WorldSet_v014/Specifications/world_set_config_v014.json
```
