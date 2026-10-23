# v005 머리·헤어 — 공용 규격

## 좌표·골격·교체

호환 계열은 `hum_adult_standard_v001`이고 새 머리·헤어의 토폴로지는 `game_parts_v005`다. 단위 m, Blender +Z 위·+Y 정면·+X 해부학적 왼쪽, 공통 지면 원점·회전 0·스케일 1을 유지한다. 7등신 성인 기본 비율과 `rig_hum_adult_common_v001`의 49개 뼈·계층·레스트 행렬을 유지했다. v004 조립 골격과 새 파츠의 참고 골격 사이의 레스트 행렬 차이는 0이다.

| 슬롯 | 새 오브젝트 / 원본 | 교체 대상 |
|---|---|---|
| `head` | `hum_adult_head_game_v005` / `Parts/hum_adult_head_game_v005.blend` | `hum_adult_head_production_v003` |
| `hair` | `hum_adult_hair_game_v005` / `Parts/hum_adult_hair_game_v005.blend` | `hum_adult_hair_production_v003` |

각 원본은 로컬 편집 메시 1개·정적 참고 골격·패킹된 텍스처 3장을 제공하며 외부 라이브러리·Action이 없다. 조립은 메시·재질을 상대 경로로 링크하고 기존 골격 하나를 parent와 Armature Modifier 대상으로 사용한다. 파츠를 머리 위치로 다시 이동하거나 참고 골격을 추가로 내보내지 않는다. 헤어는 `head` 뼈 100%, 머리는 목 경계에서 기존 웨이트를 공유하는 선형 스키닝이다. 손목·엄지 방향 수정과 기존 동작은 유지한다.

## 목 접합과 숨김

`join_head_torso` 경계의 정점 수는 32개다. [머리 명세](Specifications/head.json)의 `seam`에는 원본 머리 정점 번호, 새 정점 번호, 공통 위치·노멀·뼈 웨이트가 있다. [검증 기록](validation_v005.json)의 `seam.pairs`에는 유지한 v003 몸통과의 실제 대응 번호가 있다. v003 머리의 정점 번호를 새 머리에 그대로 적용하지 않는다.

목 경계 주변의 기존 위치를 보존하고 그 안쪽을 간소화했다. 같은 계열의 몸통과 공통 바인드 행렬을 사용한다. 경계 위치 차이 0, 웨이트 차이 0, 노멀 최대 방향 차이 약 0.0047도다. 머리·헤어 전체의 공통 원점은 지면이며 경계 중심으로 원점을 바꾸지 않는다.

헤어를 바꿀 때는 같은 슬롯의 이전 헤어만 숨기고 머리 전체를 숨기지 않는다. 두피 안쪽으로 닫는 헤어 캡과 겹친 다발은 기존 구조를 따른다. v004 상의·신발과 기존 몸통·팔·다리·하의의 가림 마스크는 그대로 유지한다. [v004 의복·신발 규격](../GameParts_v004/COMPATIBILITY.md)과 [v003 신체 접합·숨김 규격](../ProductionHigh_v003/COMPATIBILITY.md)을 따른다.

현재 머리·헤어의 조합을 검수한 결과이며, 다른 머리형·모자·어린이·다른 체형까지 자동 호환되는 것은 아니다. 기존 얼굴의 정적 파츠·스키닝 방식을 유지했으며 골격 이름이 같다고 새 얼굴 표정 기능이 추가되는 것은 아니다.

## UV·재질·텍스처

파츠당 `UV_game_v005`와 PBR 재질 1개를 사용한다. 머리는 `game_head_baked_pbr_v005`, 헤어는 `game_hair_baked_pbr_v005`다. 얼굴의 눈·입술·눈썹·피부와 헤어의 갈색 변형은 원본의 재질 구분을 UV와 텍스처로 옮겼다.

| 파일 접미사 | 색 공간 | 연결 |
|---|---|---|
| `_basecolor_v005.png` | sRGB | Base Color, 조명·그림자 미포함 |
| `_normal_v005.png` | Non-Color | Tangent-space Normal, OpenGL +Y, 강도 1 |
| `_metallic_roughness_v005.png` | Non-Color | G=거칠기, B=금속성. R은 AO 베이크가 아님 |

각 PNG는 2048×2048이며 `Textures/`에 제공하고 `.blend`에도 패킹했다. GLB에는 기존 v004의 9장과 새 6장, 총 15장을 내장한다. 외부 PNG를 편집하면 Blender 내부 패킹 이미지도 갱신하고 재저장해야 한다. 제공 GLB가 자동 갱신되지는 않는다. Base Color에만 sRGB 변환을 적용하며 노멀과 거칠기/금속성에는 감마를 적용하지 않는다.

`bake_component` 정점 속성은 대응 메시 섬을 관리하는 제작용 ID다. 이를 게임의 얼굴 파츠 ID나 뼈 인덱스로 사용하지 않는다. 제작 시 분리 배치했던 섬의 좌표는 모두 원래 위치로 복원되어 있다.

## 조립·애니메이션·전달

예시는 `Examples/hum_adult_game_head_hair_assembled_v005.blend`, GLB는 `Exports/hum_adult_game_head_hair_test_v005.glb`다. `Parts/`와 예시 사이의 상대 경로, 기존 v004와 v003 폴더 구조를 유지한다. 독립 원본은 외부 폴더 없이 열 수 있지만 조립은 유지한 원본들을 참조한다.

| 클립 | Blender 키 범위 | 반복 범위 | GLB 시간 |
|---|---|---|---|
| `hum_idle_relaxed` | 1~91 | 1~90 | 0~3초 |
| `hum_walk_fwd` | 1~31 | 1~30 | 0~1초 |
| `hum_run_fwd` | 1~21 | 1~20 | 0~약 0.667초 |

30fps·제자리 클립이다. 중복 끝 키를 추가 정지 프레임으로 재생하지 않는다. 걷기 1.15m/s·달리기 3m/s 기준과 [기존 전환 참고](../Animations/Locomotion_v001/IDLE_TRANSITIONS.md)를 유지한다. 실제 이동은 게임이 처리한다.

GLB는 v004의 머리·헤어만 교체했다. 나머지 11개 표시 메시의 정점 속성·인덱스와 세 클립 샘플러는 바이트 단위로 재사용했다. 새 skin을 추가하지 않고 동일한 joint 순서와 inverse bind matrix에 연결했다. Blender와 GLB의 축 변환이나 포즈와 Armature 변형을 중복 적용하지 않는다. 전체 예시를 다시 내보낼 때는 기존 비대상 파츠의 GLB 정점 수가 달라지지 않는지도 검증한다.

새 목 접합 틈은 0이다. 목깃 아래의 기존 상의/몸통 겹침과 이동 클립의 접지 보간 침범은 v004부터 있던 별도 QC 사항이며 이번 머리 접합 문제로 분류하지 않는다. [검수 결과](README.md)를 참고한다.
