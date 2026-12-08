# 게임용 월드 리소스 세트 v023

[v022](../WorldSet_v022/README.md)에 빠른 이동 표지석과 지역 의뢰 게시판을 더한 세트다.

- 게임 코드는 **[매니페스트 v023](world_set_manifest_v023.json)** 하나로 리소스를 읽는다.
- v022의 134개 항목은 키와 내용이 모두 그대로다.

## 새 키

- `waystone`, `quest_board`: `use`(`travel`)
- 리소스: [표지석·게시판 v001](../../Environment/Field/TravelProps_v001/README.md)

## 다시 만들기

```
blender -b --factory-startup --python tools/blender/make_world_set.py -- Resources/Game/WorldSet_v023/Specifications/world_set_config_v023.json
```
