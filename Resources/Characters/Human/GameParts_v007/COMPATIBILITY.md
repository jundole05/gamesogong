# v007 공용 규격과 교체

## 골격과 좌표

성인 7등신 공용 `rig_hum_adult_common_v001`, 49개 뼈(변형 42개 + root/소켓 7개)를 유지한다. 뼈 이름·부모 계층·바인드 행렬·수정된 손목/엄지 회전은 기존 버전과 같다. Blender는 m 단위, +Z 위, +Y 앞, +X 캐릭터 왼쪽이다. GLB는 +Y 위, -Z 앞이다. 임의로 Armature를 다시 만들거나 Apply Pose as Rest Pose를 적용하지 않는다.

독립 원본은 파츠 전체 메시 1개와 정적 참고 골격이며 Action은 없다. 조립 예시는 Parts를 상대 경로로 링크하고 공용 골격 1개로 변형한다. 예시 .blend만 다른 폴더로 이동하면 링크가 끊기므로 Resources 내 상대 폴더 구조를 유지한다. 완성 GLB는 이미지·메시·스킨·애니메이션이 내장된 독립 파일이다.

## 파츠 식별과 접합

파일/오브젝트 이름은 `hum_adult_<slot>_game_v007`이며 slot은 `torso`, `arm_L`, `arm_R`, `leg_L`, `leg_R`, `foot_L`, `foot_R`, `bottom`이다. 각 [Specifications/<slot>.json](Specifications/)의 `seams`에는 접합 ID별 source_index/new_index/position/normal/weights가 있다. `new_index`는 **해당 파츠의 편집 메시 정점 번호**다. 수정된 버텍스 수만 같다는 이유로 다른 토폴로지에 재사용하지 않는다.

| 접합 ID | 연결 파츠 | 링 정점 수 |
|---|---|---:|
| join_head_torso | v005 머리 ↔ v007 몸통 | 32 |
| join_arm.L_torso / join_arm.R_torso | v007 팔 ↔ 몸통 | 각 16 |
| join_arm.L_hand.L / join_arm.R_hand.R | v007 팔 ↔ v006 손 | 각 16 |
| join_leg.L_torso / join_leg.R_torso | v007 다리 ↔ 몸통 | 각 24 |
| join_foot.L_leg.L / join_foot.R_leg.R | v007 맨발 ↔ 다리 | 각 24 |

경계를 용접하지 않고 별도 메시로 맞춘다. 링의 좌표·스킨 웨이트·노멀을 함께 보존하며 경계만 이동하거나 새로 스무딩하지 않는다. [validation_v007.json](validation_v007.json)의 `seams.mapping`은 실제 양쪽 Blender 정점 번호 대응이다. [delivery_audit_v007.json](Specifications/delivery_audit_v007.json)의 `export_boundary_mapping`은 독립 전체/full, 착용/worn, 기본 신체/body GLB의 정점 대응이다. 하나의 편집 정점이 노멀 경계에서 여러 GLB 정점으로 분리될 수 있다. 착용 GLB에서 가려져 제거된 경계는 빈 배열이다.

## 신체 숨김

마스크 이름과 정점 그룹 이름은 다르다. 실제 **표시할 정점** 그룹은 아래와 같다. MASK threshold=0.5, invert=False이며 파츠별 `coverage`의 연속 번호 범위는 [시작 포함, 끝 제외)이다. `mask_templates`에 실제 모디파이어 이름과 적용 순서를 기록했다. 모든 마스크는 Armature보다 앞에 둔다.

| 신체 파츠 | 활성 표시 그룹 |
|---|---|
| 몸통 | visible_top_v001, visible_bottom_v001 |
| 좌우 팔 | visible_top_v001 |
| 좌우 다리 | visible_bottom_v001, visible_shoes_v001 |
| 좌우 맨발 | 신발 착용 시 오브젝트 전체 숨김 |

여러 의복이 동시에 장착되면 해당 표시 마스크를 순서대로 적용해 교집합을 남긴다. 착용 조립은 상의·하의·신발을 표시하고 위 마스크를 활성화한다. 맨발 조립은 상의·하의·신발을 숨기고 모든 신체 MASK를 끄며 양발을 표시한다. 머리·헤어와 양손은 두 조립 모두 유지한다.

GLB 착용본에는 이미 가림을 반영해 숨겨진 신체 면을 제거했다. 의복 메시만 끄면 가려진 몸이 복원되지 않는다. 탈의·교체에는 **독립 전체 파츠 GLB** 또는 기본 신체 GLB를 기준으로 올바른 숨김 상태를 다시 조립해야 한다. 모든 부위를 동시에 맨몸/착용 중복 표시하지 않는다. 새로운 의복 실루엣은 기존 가림 마스크가 맞는지 별도 확인해야 한다.

## 재질과 내보내기

새 신체 7개는 조립에서 `game_skin_common_v007` 하나를 재사용한다. 원본 `prod_skin_warm_v003`의 linear RGBA=(0.4, 0.265, 0.175, 1), roughness=0.57, metallic=0이다. 편집용 UV는 제공하지만 현재 균일 피부 GLB는 UV·탄젠트를 생략한다. 새 피부 텍스처가 생기면 UV/노멀 분리 후 GLB 정점을 다시 집계해야 한다.

하의는 `game_bottom_baked_pbr_v007`, UV_game_v007과 2048px BaseColor/Normal/MetallicRoughness 3장을 쓴다. Normal은 OpenGL +Y, Non-Color다. MR은 G=roughness/B=metallic/R=1이고 AO 입력에 연결하지 않는다. 텍스처는 외부 PNG, Blender 내부 패킹, GLB 내장에 같은 픽셀로 저장했다.

기존 머리·헤어 v005 / 양손 v006 / 상의·신발 v004의 메시와 재질은 그대로 유지한다. 이 파츠들의 재질을 새 피부 공유 재질로 임의 교체하지 않는다.

## 애니메이션과 접지

| 클립 | Blender 키 범위 | 반복 재생 범위 | GLB 시간 |
|---|---|---|---|
| hum_idle_relaxed | 1–91 | 1–90 | 0–3초 |
| hum_walk_fwd | 1–31 | 1–30 | 0–1초 |
| hum_run_fwd | 1–21 | 1–20 | 0–2/3초 |

30fps, 제자리 동작이며 마지막 키는 루프 닫힘용이다. 이전 블렌딩/보행 위상 규칙을 따른다. root 모션·손목/엄지 보정을 새로 덧씌우지 않는다. 세 클립의 이름으로 선택하고 배열 순서에 의존하지 않는다. 새로 불러오는 Blender 장면은 fps를 30으로 설정한 뒤 가져와야 같은 프레임 번호로 비교할 수 있다.

맨발 레스트 발바닥은 z≈0이고 기존 신발 밑창도 같은 바닥 기준을 쓴다. 동작 보간에서는 기존 원본의 침범이 남아 있으므로 임의로 파츠별 높이를 더하지 않는다. 신발/맨발 최저점과 원본 대비 변화는 [검증 기록](validation_v007.json)의 `ground`를 참조한다. 접지 보정은 기존 클립을 바꾸는 후속 작업으로 분리한다.
