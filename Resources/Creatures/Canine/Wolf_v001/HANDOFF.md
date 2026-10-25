# 늑대 v001 인계

현재 단계는 **몸·골격 사용자 검수 대기**다. 새 이동/공격 동작이나 다음 에셋은 진행하지 않았다.

## 사용할 파일

- `Exports/canine_wolf_base_v001.glb`: 늑대 1개, 스킨 1개, 새 개과 33본, 불투명 PBR 1재질, 내장 텍스처 3개. 게임 애니메이션 0개.
- `Parts/canine_wolf_base_v001.blend`: 같은 게임 밀도의 편집 메시·스키닝·공용 리그. 고밀도 원본이 아니다.
- `Parts/canine_medium_common_v001.blend`: 동일한 골격만 분리한 참고 원본.
- `Examples/canine_wolf_static_joint_qc_v001.blend`: 중립 포함 6개 고정 포즈. 게임용 클립으로 내보내지 않았다.
- `Examples/canine_wolf_cottage_scale_v001.blend`: 최신 성인과 기존 주택·자연환경을 링크 참조한 비례 장면. 경관 전체를 늑대 GLB에 포함하지 않았다.

## 전달 규격

| 항목 | 값 |
|---|---|
| 식별자 | canine_wolf_base_v001 |
| 리그 계열 | canine_medium_common_v001 |
| 기준 크기 | 어깨 약 0.8m, 귀 포함 높이 1.125m |
| Blender 축 | +Y 앞, +Z 위, +X 실제 오른쪽 .R |
| glTF 축 | -Z 앞, +Y 위, +X 실제 오른쪽 .R |
| 원점/접지 | 몸 중심 기준 지면 (0,0,0), 네 발 바닥 Z=0(Blender) |
| 원본/GLB 정점 | 2,980 / 3,470 |
| 삼각형/본 | 5,808 / 33 |
| 재질/텍스처 | 1 / 3×1024² |
| 스킨 | 선형, 최대 4본 영향, 별도 런타임 IK/물리 없음 |
| 새 Action/GLB animation | 0 / 0 |

정확한 본 계층·바인드 행렬·부위 선택/후속 교체 경계·PBR 채널은 `CANINE_SPEC.md`와 `Specifications/`에 있다. 이 늑대에 인간형 49본 리그나 기존 성인의 역전된 좌우 ID를 적용하지 않는다. 종에 적대/중립 같은 성향을 굽지 않았다. 충돌체·피해 판정·AI·공격/보행·LOD는 이번 에셋에 포함하지 않는다.

검수 이미지는 실제 모델을 렌더한 PNG다. `wolf_four_views_v001.png`, `wolf_skeleton_side_labeled_v001.png`, `wolf_skeleton_front_labeled_v001.png`, `wolf_joint_qc_contactsheet_v001.png`, 관절 확대 3장, `wolf_adult_scale_v001.png`, `wolf_small_size_comparison_v001.png`부터 확인한다. 남은 확인 사항과 검증 범위는 `QC_REPORT.md`를 따른다.

이번 채팅에서는 게임 코드·빌드·실행·성능 시험을 하지 않았다. Resources의 이번 버전 폴더에만 결과물을 추가하고 관련 작업을 main에 로컬 커밋했다. 원격 푸시는 하지 않았다. 기존 IDE 사용자 설정 변경은 이번 커밋에 넣지 않았다.
