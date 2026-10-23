# v004 신발·상의 호환 및 교체 규격

## 공용 골격과 파츠

계열은 `hum_adult_standard_v001`이다. `rig_hum_adult_common_v001`의 49개 뼈 이름·계층·레스트 행렬을 유지한다. 새 파츠의 참고 골격과 조립 골격 사이의 레스트 행렬 최대 차이는 0이다. m 단위, Blender +Z 위·+Y 정면·+X 해부학적 왼쪽, 양발 사이 지면 원점, 메시 회전 0·스케일 1을 유지한다. 각 파츠를 머리나 발 위치로 추가 이동해서 붙이지 않는다.

| 슬롯 | 오브젝트와 원본 | 교체 대상 |
|---|---|---|
| `top` | `hum_adult_top_game_v004`, `Parts/hum_adult_top_game_v004.blend` | `hum_adult_top_production_v003` |
| `footwear.L` | `hum_adult_shoe_L_game_v004`, `Parts/hum_adult_shoe_L_game_v004.blend` | `hum_shoe_leather_hd.L_v002` |
| `footwear.R` | `hum_adult_shoe_R_game_v004`, `Parts/hum_adult_shoe_R_game_v004.blend` | `hum_shoe_leather_hd.R_v002` |

각 원본은 로컬 편집 가능한 메시 한 개·참고 골격·패킹된 PBR 텍스처 세 장을 가진다. 외부 라이브러리와 애니메이션은 없다. 조립 시에는 **기존 공용 골격 하나**를 사용하고, 새 파츠의 Armature Modifier와 parent를 그 골격에 연결한다. 참고 골격을 세 개 더 내보내지 않는다. Armature는 선형 스키닝이며 정점당 최대 4개 영향이다. 기존 손목·엄지 방향 수정은 그대로 사용한다.

## 조립·숨김

같은 슬롯의 기존 메시를 먼저 숨기거나 제외한 뒤 새 파츠 하나만 표시한다. `Examples/hum_adult_game_top_shoes_assembled_v004.blend`에는 다음 상태가 이미 적용되어 있다.

| 장착 | 신체 처리 |
|---|---|
| 상의 | 기존 v003 몸통·양팔의 `COVERAGE_top` Mask 유지 |
| 하의 | 기존 몸통·양다리의 `COVERAGE_bottom` Mask 유지 |
| 신발 | 해당 맨발 전체 숨김 + 다리의 `COVERAGE_footwear_leather_v001` Mask 유지 |

이번에는 신체·하의 토폴로지와 마스크를 변경하지 않았다. 따라서 [v003 접합·숨김 규격](../ProductionHigh_v003/COMPATIBILITY.md)과 [v003 정점 범위](../ProductionHigh_v003/Specifications/coverage_ranges_v003.json)를 그대로 사용한다. 새 상의·신발의 정점 번호는 각 파츠 안에서만 유효하며 신체 접합 링의 번호로 사용하지 않는다.

신발을 벗기면 해당 신발을 숨기고 같은 쪽 맨발 표시를 켜며 신발용 다리 Mask만 끈다. 상의를 벗기면 상의를 숨기고 상의용 Mask만 끈다. 다른 의복의 마스크는 유지한다. 다른 체형·어린이·다른 바지·장갑 등과의 호환을 이번 검수로 보장하지 않는다.

## 텍스처와 PBR

파츠당 `UV_game_v004` 하나와 `game_<top 또는 shoe_L/R>_baked_pbr_v004` 재질 하나를 사용한다.

| PNG 접미사 | 색 공간 | 연결 |
|---|---|---|
| `_basecolor_v004.png` | sRGB | Base Color, 조명·그림자 미포함 |
| `_normal_v004.png` | Non-Color | Tangent-space Normal, OpenGL +Y, 강도 1 |
| `_metallic_roughness_v004.png` | Non-Color | G=거칠기, B=금속성. R은 채운 영역에서 1이며 AO를 베이크한 맵이 아님 |

모든 이미지는 2048×2048 PNG다. GLB에는 내장하며 외부 URI가 없다. Base Color만 sRGB에서 선형으로 변환하고 노멀과 거칠기/금속성에 색 감마를 적용하지 않는다. 원본의 7개 신발 재질·3개 상의 재질의 구분은 UV와 텍스처로 표현한다. 끈·패널·밑창 등 형상을 따로 합치거나 제거할 필요는 없다.

`Textures/`는 전달·편집용 외부 사본이고 `.blend`에는 같은 이미지가 패킹되어 있다. 외부 PNG를 편집하면 Blender 내부 패킹 이미지도 다시 불러오고 패킹한 뒤 저장해야 한다. PNG만 바꿔서 기존 GLB가 자동 갱신된다고 가정하지 않는다.

## 애니메이션과 내보내기

| 클립 | Blender 키 범위 | 반복 재생 범위 | GLB 시간 |
|---|---|---|---|
| `hum_idle_relaxed` | 1~91 | 1~90 | 0~3초 |
| `hum_walk_fwd` | 1~31 | 1~30 | 0~1초 |
| `hum_run_fwd` | 1~21 | 1~20 | 0~약 0.667초 |

30fps·제자리 동작이며 끝 키는 루프 연결용 중복 포즈다. 중복 끝 키를 추가로 정지 재생하지 않는다. 걷기 기준 속도 1.15m/s, 달리기 3m/s와 [기존 전환 참고](../Animations/Locomotion_v001/IDLE_TRANSITIONS.md)를 유지한다. 실제 이동은 게임이 처리한다.

제공 GLB는 기존 v003 테스트 GLB에서 **이번 세 파츠만 교체**했다. 나머지 10개 표시 메시의 정점 속성·인덱스와 세 애니메이션 샘플러는 바이트 단위로 유지했다. 새로운 스키닝 joint 인덱스 순서·바인드 행렬을 대조한 뒤 같은 skin에 연결했다. 원본 신체 메시를 포즈 상태로 구운 뒤 다시 Armature로 변형하는 이중 적용은 하지 않았다.

전체 Blender 예시를 다시 일괄 내보내면 내보내기 옵션·UV·노멀 경계 때문에 이번에 바꾸지 않은 메시의 GLB 정점 수가 달라질 수 있다. 재내보내기 시 원본 편집 정점과 GPU 정점·삼각형 수를 구별하고, 0초 시작·49개 joint·세 클립·텍스처·바인드를 다시 검증한다. `.blend`의 +Z 위와 GLB의 +Y 위 좌표 변환을 두 번 적용하지 않는다.

## 맞춤 검수의 범위

대표 13개 자세의 팔·손/상의 및 바지/신발 교차는 0쌍이다. 기존 목깃 안쪽 신체 겹침과 이동 클립의 보간 접지 침범은 [README의 검수 결과](README.md)에 수치로 기록했다. 파츠를 교체했다고 기존 애니메이션의 지면 오차가 수정된 것으로 취급하지 않는다. 다른 의복·체형·지형·동작은 새 조합 검수가 필요하다.
