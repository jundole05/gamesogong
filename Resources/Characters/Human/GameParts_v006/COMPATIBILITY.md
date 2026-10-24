# v006 양손 — 공용 파츠 호환·교체 규격

## 공통 기준

호환 계열은 `hum_adult_standard_v001`, 새 손의 토폴로지는 `game_parts_v006`이다. m 단위, Blender +Z 위·+Y 정면·+X 해부학적 왼쪽, 지면 공통 원점·회전 0·스케일 1을 유지한다. `rig_hum_adult_common_v001`의 49개 뼈 이름·계층·레스트 행렬과 수정된 손목·엄지 방향을 유지했다. 기존 조립과 참고 골격 사이의 레스트 행렬 차이는 0이다.

| 슬롯 | 새 오브젝트 / 원본 | 교체 대상 |
|---|---|---|
| `hand.L` | `hum_adult_hand_L_game_v006` / `Parts/hum_adult_hand_L_game_v006.blend` | `hum_adult_hand_L_production_v003` |
| `hand.R` | `hum_adult_hand_R_game_v006` / `Parts/hum_adult_hand_R_game_v006.blend` | `hum_adult_hand_R_production_v003` |

각 원본은 로컬 편집 메시 1개·정적 참고 골격·패킹된 텍스처 3장을 가지며 외부 라이브러리와 Action이 없다. 조립 시 기존 골격 하나를 parent와 Armature Modifier 대상으로 사용한다. 손을 손목 위치로 다시 이동하거나 참고 골격을 추가로 내보내지 않는다. 선형 스키닝이며 현재 실제 뼈 영향은 최대 3개이고 내보내기는 4개 슬롯을 사용한다.

## 손목 접합과 조립

`join_arm.L_hand.L`, `join_arm.R_hand.R` 경계는 각각 16개 정점이다. [왼손](Specifications/hand_L.json)과 [오른손](Specifications/hand_R.json)의 `seam`에는 원본 정점 번호·새 정점 번호·위치·노멀·웨이트가 있다. [검증 기록](validation_v006.json)의 `seams.L/R.pairs`에는 기존 팔과의 정점 대응 번호가 있다. v003 손의 번호를 새 손에 그대로 적용하지 않는다.

같은 슬롯의 이전 손을 숨기거나 제외한 뒤 새 손 하나만 표시한다. 손톱은 각 손 안의 별도 메시 섬이며 기존 손가락 뼈의 웨이트로 변형된다. 손목 경계의 위치와 웨이트를 바꾸지 않는다. 같은 이름의 뼈만 있다는 이유로 다른 체형·어린이·다른 팔과 자동 호환된다고 취급하지 않는다.

조립 예시는 [v005 예시](../GameParts_v005/Examples/hum_adult_game_head_hair_assembled_v005.blend)에서 양손만 교체했다. 머리·헤어·의복·신발과 몸통·팔·다리·발의 토폴로지 및 의복 마스크는 유지한다. 기존 [v005 머리·헤어](../GameParts_v005/COMPATIBILITY.md), [v004 의복·신발](../GameParts_v004/COMPATIBILITY.md), [v003 신체 접합·숨김](../ProductionHigh_v003/COMPATIBILITY.md) 규격을 따른다.

## UV·PBR

파츠당 `UV_game_v006`과 `game_hand_L_baked_pbr_v006` 또는 `game_hand_R_baked_pbr_v006` 재질 하나를 사용한다. 피부와 손톱의 구분은 UV·텍스처로 옮겼고 주요 형태는 메시로 유지했다.

| PNG 접미사 | 색 공간 | 연결 |
|---|---|---|
| `_basecolor_v006.png` | sRGB | Base Color, 조명·그림자 미포함 |
| `_normal_v006.png` | Non-Color | Tangent-space Normal, OpenGL +Y, 강도 1 |
| `_metallic_roughness_v006.png` | Non-Color | G=거칠기 / B=금속성. R은 AO 베이크가 아님 |

이미지는 모두 2048×2048이다. 외부 PNG는 `Textures/`에 제공하며 같은 픽셀을 `.blend`에 패킹하고 GLB에도 내장한다. Base Color에만 sRGB 변환을 적용하고 노멀·거칠기/금속성에는 감마를 적용하지 않는다. PNG를 외부에서 수정하면 Blender 내부 패킹 이미지와 GLB도 갱신해야 한다.

`bake_component`는 원본과 새 피부·손톱 메시 섬을 대응시키는 제작용 정점 속성이다. 게임의 뼈 인덱스나 장비 슬롯 ID로 사용하지 않는다. 베이크 시 분리 배치한 섬은 모두 원래 위치로 복원되어 있다.

## 동작·내보내기

기존 30fps 제자리 클립을 유지한다. `hum_idle_relaxed`는 키 1~91·반복 1~90·GLB 0~3초, `hum_walk_fwd`는 1~31·반복 1~30·0~1초, `hum_run_fwd`는 1~21·반복 1~20·0~약 0.667초다. 중복 끝 키를 추가 정지 프레임으로 재생하지 않는다. 기존 걷기 1.15m/s·달리기 3m/s 참고와 [전환 규칙](../Animations/Locomotion_v001/IDLE_TRANSITIONS.md)을 유지한다.

제공 GLB는 v005의 양손만 교체했다. 나머지 11개 표시 메시 속성·인덱스와 세 애니메이션 샘플러는 바이트 단위로 유지했다. 새 손은 기존 skin의 같은 joint 순서와 inverse bind matrix에 연결한다. Blender/GLB 축 변환이나 포즈와 Armature를 중복 적용하지 않는다. 손목·엄지 방향을 게임에서 다시 임의 회전시키지 않는다.

임시 손가락 굽힘은 진단용이며 세 게임 클립에 추가하지 않았다. 신규 손잡기·공격·무기 그립 동작은 해당 자세에서 별도 맞춤이 필요하다. 기존 목깃 내부 겹침과 하체의 접지 보간 침범은 새 손목 접합 결과와 구분한다. 손목 틈은 검수한 283개 시점에서 0이며 자세·표본별 수치는 [검수 결과](README.md)에 기록했다.
