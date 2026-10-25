# 개과 늑대 기본형 v001 — 몸·골격 검수용

성인과 기존 마을 경관에 맞춘 첫 게임용 늑대 기본형이다. 처음부터 게임 메시로 제작했으며 고밀도 원본이나 후속 감량 단계는 없다. 성향·적대 여부·스토리는 확정하지 않았다. **이번 결과는 몸·스키닝·정지 포즈까지이며 걷기·달리기·공격 클립은 없다.**

## 먼저 볼 파일

| 용도 | 파일 |
|---|---|
| 편집 원본 | [canine_wolf_base_v001.blend](Parts/canine_wolf_base_v001.blend) |
| 독립 공용 골격 | [canine_medium_common_v001.blend](Parts/canine_medium_common_v001.blend) |
| 게임 교환 파일 | [canine_wolf_base_v001.glb](Exports/canine_wolf_base_v001.glb) |
| 정지 관절 6포즈 | [관절 검수 Blender](Examples/canine_wolf_static_joint_qc_v001.blend) |
| 기존 성인·집·자연환경과 비례 | [경관 검수 Blender](Examples/canine_wolf_cottage_scale_v001.blend) |
| 정면·측면·후면·쿼터뷰 | [4면 비교](Previews/wolf_four_views_v001.png) |
| 관절 굽힘 | [정지 포즈 비교](Previews/wolf_joint_qc_contactsheet_v001.png) |
| 관절 확대 | [앞다리](Previews/wolf_fore_joint_detail_v001.png) · [뒷다리](Previews/wolf_hind_joint_detail_v001.png) · [꼬리 뿌리](Previews/wolf_tail_root_detail_v001.png) |
| 개과 뒷다리·본 구조 | [측면 골격](Previews/wolf_skeleton_side_labeled_v001.png) |
| 실제 .R/.L 확인 | [정면 골격](Previews/wolf_skeleton_front_labeled_v001.png) |
| 작은 표시 크기 | [크기 비교](Previews/wolf_small_size_comparison_v001.png) |

![실제 게임용 메시](Previews/wolf_quarter_v001.png)

## 실제 수치

| 항목 | 값 |
|---|---:|
| Blender 편집 정점 | 2,980 |
| GLB 정점 — UV·노멀·탄젠트 분리 포함 | 3,470 |
| 삼각형 — 원본/GLB 동일 | 5,808 |
| 메시 객체 / GLB primitive | 1 / 1 |
| 본 | 33 |
| 정점당 본 영향 | 최대 4, 정규화 |
| 재질 | 1, 불투명 PBR |
| 텍스처 | 3 × 1024² PNG |
| 새 Action / GLB animation | 0 / 0 |

기준 문서의 중형 사족동물 3,000~7,000삼각형 범위에서 실루엣과 관절에 면을 배분했다. 편집 정점과 GLB 정점의 차이는 감량 전후 차이가 아니다. 같은 메시의 UV 등 경계 분리 때문이다.

## 검수 순서

1. 4면·성인 비례 렌더에서 몸통, 머리, 귀, 발, 꼬리의 형태를 본다.
2. 측면 골격에서 앞 팔꿈치/앞발목과 뒷무릎/뒷발목(hock)을 구별한다. 정면 골격에서 파랑 `.R`(+X), 주황 `.L`(-X)을 확인한다.
3. 관절 예시를 열면 `QC_neutral`, `QC_foreleg_flex`, `QC_hindleg_flex`, `QC_neck_turn`, `QC_jaw_open`, `QC_tail_bend`가 3×2 배열로 놓여 있다. 각 리그는 고정 Pose 변환만 가지며 타임라인을 재생하는 예시가 아니다.
4. [QC_REPORT.md](QC_REPORT.md)의 한계·후속 검수 항목을 함께 확인한다. 이번 정지 각도 검수를 전체 보행·전투 동작 검증으로 해석하지 않는다.

원본은 메시와 리그만 포함한다. 조명·바닥·검수용 복제·기존 인물/환경은 GLB에 들어 있지 않다. 경관 예시는 Resources의 기존 파일을 상대 경로로 링크한다. 이 폴더만 다른 위치로 옮길 때에는 경관 예시의 참조를 다시 연결해야 한다. 독립 원본은 이미지를 패킹했고 GLB는 3개 이미지를 내장한다.

규격은 [CANINE_SPEC.md](CANINE_SPEC.md), 검사 수치는 `Specifications/`, 참고 자료는 [REFERENCES.md](REFERENCES.md)에 있다. 사용자 검수 후 동작 제작 여부를 결정한다.
