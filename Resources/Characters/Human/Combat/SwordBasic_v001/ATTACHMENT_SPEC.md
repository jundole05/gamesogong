# 한손검 부착 규격 v001

## 독립 메시 좌표

- 에셋 ID / 객체: `prop_sword_common_v001`.
- 단위 m, Blender +Z가 칼끝 방향, +X가 칼날 폭, +Y가 두께 방향.
- 원점 `(0,0,0)`은 손잡이 중앙이다. 바닥 배치용 원점이 아니다.
- 칼날 뿌리 `(0,0,0.083)`, 칼끝 `(0,0,0.840)`.
- 손잡이 범위는 대략 z=-0.062~+0.059m, 가드는 z 약 +0.06~+0.085m다.
- 독립 파일은 원점 0, 회전 0, 스케일 1이다. 검은 정적 메시이며 캐릭터 손 뼈에 객체로 부착한다.

## Blender 오른손 기준

대상은 공용 `rig_hum_adult_common_v001`의 **`hand.R`**다. `socket_hand.R`로 바꾸면 아래 행렬을 그대로 사용할 수 없다.

열벡터 기준 `M_world_sword = M_world_rig × M_pose_hand.R × M_attach`:

```text
M_attach (Blender hand bone coordinates)
[ 0  0  1  0.000 ]
[ 1  0  0  0.084 ]
[ 0  1  0  0.030 ]
[ 0  0  0  1.000 ]
```

검의 +Z는 손 뼈 +X(엄지 쪽), 검 +X는 손 뼈 +Y, 검 +Y는 손 뼈 +Z에 대응한다. 오른손 그립만 이번에 검수했다. 왼손 부착에 부호 반전만 적용해 호환된다고 간주하지 않는다.

Blender의 BONE 부모 원점은 뼈 꼬리이므로 조립 원본은 `matrix_parent_inverse = Translation(0,-hand.R.length,0)`으로 보정한 뒤 `matrix_basis=M_attach`를 사용한다. 위 식은 뼈 머리 기준 pose 행렬이므로 꼬리 보정을 또 더하지 않는다.

## GLB 좌표와 부착

독립 GLB는 glTF +Y 위 규격으로 내보냈다. 독립 검의 좌표 변환은 Blender `(x,y,z)`→GLB `(x,z,-y)`다. 독립 GLB의 칼날 뿌리는 `(0,0.083,0)`, 끝은 `(0,0.840,0)`이다.

조립 GLB에서 검은 기존 `hand.R` 노드의 자식이다. 그 노드의 실제 `translation`·`rotation`·`scale`은 [glb_preservation_v001.json](Specifications/glb_preservation_v001.json)의 `sword_local_node`를 사용한다. Blender 행렬에 전역 축 변환만 적용한 값을 뼈 로컬 행렬로 오해하지 않는다. 이미 부착된 조립 GLB에 독립 검을 다시 붙이지 않는다.

칼날 기준점은 시각적 위치·후속 연출 참고다. 이번에 충돌체·히트박스·피해 범위·궤적 효과를 제공한 것이 아니다.

## 재질·원본

하나의 PBR 재질, 세 장의 512² 이미지다. Blender 원본에 패킹했고 GLB에도 내장했다. 철은 금속성 약 0.88·거칠기 약 0.64, 가죽은 금속성 0·거칠기 약 0.77을 중심으로 변동한다. 노멀 강도는 0.6이다. Base Color에는 스튜디오 조명이나 그림자를 굽지 않았다.

손가락 조정은 새 공격 Action에만 있다. 손 메시·손톱·손목 경계·웨이트·바인드와 기존 세 Action은 수정하지 않았다. 다른 손·체형·장갑을 쓰면 그립 간격을 새로 검수해야 한다.
