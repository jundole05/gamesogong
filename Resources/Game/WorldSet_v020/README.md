# 게임용 월드 리소스 세트 v020

[v019](../WorldSet_v019/README.md)에 무기·갑옷 바닥 전리품 24개를 더한 세트다.

- 게임 코드는 **[매니페스트 v020](world_set_manifest_v020.json)** 하나로 리소스를 읽는다.
- 연결 작업은 [CODE-022](../../../docs/coding-requests/CODE-022_items_inventory.md)이다.
- v019의 96개 항목은 키와 내용이 모두 그대로다. 기존 `loot_weapon`·`loot_armour`도 남아 있다.

## 새 키

`loot_<weapon|armor>_<guardian|tracker|vanguard>_t<1~4>` 24개다.

- **각 항목의 필드:** `kind`, `variant`(0~2), `tier`(1~4), `icon`(인벤토리 아이콘 경로).
- 바닥에 눕힌 모양이고, 원점은 바닥이다. 높이는 최대 0.62m다.
- 리소스: [아이템 모델·아이콘 v001](../../UI/Items_v001/README.md)

## 다시 만들기

```
blender -b --factory-startup --python tools/blender/make_world_set.py -- Resources/Game/WorldSet_v020/Specifications/world_set_config_v020.json
```
