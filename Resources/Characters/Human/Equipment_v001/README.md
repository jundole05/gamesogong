# 주인공 장비 모델 v001

무기 27개와 방어구 27벌. 파일 이름은 `worn_<장비 키>_v001.glb`, 키는 `EquipmentItem::IconKey()`와 같다.

- 무기: 주인공 모델의 검 노드(`prop_sword_common_v001`) 좌표로 만들었다. 게임은 그 노드의 자리에 그린다.
- 방어구: 주인공과 같은 뼈대에 붙어 있고 동작은 없다. 게임이 주인공의 자세를 뼈 이름으로 옮긴다.
  윗옷, 바지, 신발을 대신하며, 메시 이름에 `_helmet`이 있으면 머리카락도 가린다.

## 다시 만들기

```
blender -b --factory-startup Resources/Characters/Human/GameLODW_v010/Examples/hum_adult_lodw_worn_sword_v010.blend --python tools/blender/make_equipment.py -- models
```

`models` 대신 `icons`(아이콘), `portraits`(가방 화면 그림)를 쓸 수 있고, 뒤에 키 일부를 적으면 그것만 만든다. 만들 때 생기는
`Textures` 폴더는 GLB에 들어 있으므로 커밋하지 않는다. 무기와 방어구를 바꾸면 바닥 모델도 함께 바뀌므로 월드셋을 다시 만든다.
