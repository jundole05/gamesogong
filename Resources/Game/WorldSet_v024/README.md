# 게임용 월드 리소스 세트 v024

[v023](../WorldSet_v023/README.md)에 마을 금고를 더한 세트다.

- 게임 코드는 **[매니페스트 v024](world_set_manifest_v024.json)** 하나로 리소스를 읽는다.
- v023의 136개 항목은 키와 내용이 모두 그대로다.

## 새 키

- `village_treasury`: `use`(`economy`)
- 리소스: [마을 금고 v001](../../Environment/Field/Treasury_v001/README.md)

## 다시 만들기

```
blender -b --factory-startup --python tools/blender/make_world_set.py -- Resources/Game/WorldSet_v024/Specifications/world_set_config_v024.json
```
