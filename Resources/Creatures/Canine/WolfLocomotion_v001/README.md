# 늑대 기본 대기·걷기·달리기 v001

Wolf_v001의 메시·UV·재질·33본 바인드를 유지해 세 개의 제자리 반복 동작을 제작했다. 새 버전에서 어깨·엉덩이 접합부 266정점의 웨이트만 정리했다. 기존 파일은 수정하지 않았다. 사용자 동작 검수 대기 상태다.

## 먼저 확인할 결과

| 용도 | 파일 |
|---|---|
| 세 Action 편집 원본 | [canine_wolf_locomotion_v001.blend](Parts/canine_wolf_locomotion_v001.blend) |
| 세 클립·스킨·내장 텍스처 | [게임용 GLB](Exports/canine_wolf_locomotion_v001.glb) |
| 세 동작 4방향 영상 | [전체 미리보기](Videos/canine_locomotion_overview_v001.mp4) |
| 개별 반복 영상 | [대기](Videos/canine_idle_relaxed_loop_v001.mp4) · [걷기](Videos/canine_walk_loop_v001.mp4) · [달리기](Videos/canine_run_loop_v001.mp4) · [달리기 0.5배속](Videos/canine_run_slow_motion_v001.mp4) |
| 재생용 Blender 예시 | [대기](Examples/canine_wolf_locomotion_review_v001.blend) · [걷기](Examples/canine_wolf_walk_review_v001.blend) · [달리기](Examples/canine_wolf_run_review_v001.blend) |
| 연속 자세 | [걷기](Previews/canine_walk_sequence_v001.png) · [달리기](Previews/canine_run_sequence_v001.png) |
| 관절 확대 연속 자세 | [걷기](Previews/canine_walk_joint_sequence_v001.png) · [달리기](Previews/canine_run_joint_sequence_v001.png) |
| 전환 참고 | [기준 자세 Blender](Examples/canine_locomotion_phase_reference_v001.blend) · [이미지](Previews/transition_reference_poses_v001.png) · [설명](TRANSITIONS.md) |

영상은 실제 스킨 메시를 매 프레임 렌더했다. 정면·실제 오른쪽 측면·후면·쿼터뷰를 동시에 보여주고 주기 위상과 지지발을 표시한다. 네 개의 고정 검수 무대이며 게임 배치 예시는 아니다. Blender 원본과 GLB에는 늑대 한 마리만 들어 있다. 조명·바닥·검수 복제는 GLB에 포함하지 않았다.

## 클립 요약

| Action / GLB 이름 | 프레임(60fps) | 길이 | 권장 전진 속도 | 한 주기 이동 거리 |
|---|---:|---:|---:|---:|
| canine_idle_relaxed | 1–181 | 3.0초 | 0 | 0 |
| canine_walk | 1–73 | 1.2초 | 0.65m/s | 0.78m |
| canine_run | 1–49 | 0.8초 | 2.00m/s | 1.60m |

모두 root의 위치·회전이 고정된 제자리 동작이다. GLB 시간은 각 클립 0초에서 시작한다. 마지막 프레임은 첫 프레임과 같은 루프 경계다. 반복할 때 끝 자세와 다음 첫 자세를 두 번 유지하지 않는다.

걷기는 HR→FR→HL→FL의 4박자, 달리기는 HR→(HL+FR)→FL의 좌측 앞발 선행 3박자 캔터다. 달리기는 0.624–0.8초에 짧은 체공 구간이 있다. 표기 FR/FL=오른/왼 앞발, HR/HL=오른/왼 뒷발이며 `.R`은 실제 +X다.

## 수치와 검수

- 편집 정점 2,980 / GLB 정점 3,470 / 삼각형 5,808 / 본 33.
- 사용 재질 1 / 1024² PNG 3장 / 최대 4본 영향 / 새 Action과 GLB 클립 각각 3개.
- 기존 좌표·면·UV·재질·본 이름·부모·바인드 행렬 유지. 국소 웨이트 변경 내역은 `Specifications/weight_changes_v001.json`.
- 120Hz 평가에서 대기 발바닥 오차 약 0.00023mm, 걷기 약 0.233mm, 캔터 약 0.503mm 이하. 루프 시작·끝 평가 메시 차이 0.
- GLB를 재가져와 클립별 14개 자세를 비교했다. 최대 최근접 정점 오차는 0.000001m 미만이다.

상세 제작·접촉 시점은 [ANIMATION_SPEC.md](ANIMATION_SPEC.md), 전환은 [TRANSITIONS.md](TRANSITIONS.md), 검사 범위와 잔여 사항은 [QC_REPORT.md](QC_REPORT.md), 코딩 워크 인계 정보는 [HANDOFF.md](HANDOFF.md)에 있다. 게임 코드·빌드·실행·성능 시험·다음 동작 제작·원격 푸시는 하지 않았다.
