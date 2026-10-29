# 게임용 월드 리소스 세트 v019

[v018](../WorldSet_v018/README.md)에 길·필드 소품 8종을 더한 세트다.

- 게임 코드는 **[매니페스트 v019](world_set_manifest_v019.json)** 하나로 리소스를 읽는다.
- 연결 작업은 [CODE-021](../../../docs/coding-requests/CODE-021_field_props.md)이다.
- v018의 88개 항목은 키와 내용이 모두 그대로다.

| 새 키 | 쓰는 곳(`use`) | 내용 |
|---|---|---|
| `field_sign_post` | road | 이정표 기둥 |
| `field_sign_arrow` | road | 이정표 화살표 판(+X). `arrow_heights_m`에 꽂는 높이 |
| `field_cairn` | road | 길가 돌무더기 |
| `field_rest_stop` | road | 쉼터(의자, 작은 우물) |
| `field_ruined_tower` | field | 무너진 옛 탑 |
| `field_stone_circle` | field | 돌 원형 제단 |
| `field_abandoned_cart` | field | 버려진 수레 |
| `field_shrine` | field | 작은 사당 |

- 리소스: [길·필드 소품 v001](../../Environment/Field/FieldProps_v001/README.md)

## 다시 만들기

```
blender -b --factory-startup --python tools/blender/make_world_set.py -- Resources/Game/WorldSet_v019/Specifications/world_set_config_v019.json
```
