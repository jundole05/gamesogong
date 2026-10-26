# 늑대 물기·피격·사망 v001

기준 원본은 `Resources/Creatures/Canine/WolfLocomotion_v001/Parts/canine_wolf_locomotion_v001.blend`다. 기존 이동 3개를 보존하고 물기·피격·사망 3개를 추가했다. 메시·UV·재질·웨이트와 33본 바인드를 유지했으며 새 뼈·실행 중 IK·래그돌·물리는 없다. 사용자 동작 검수 대기 상태다.

## 볼 파일

| 용도 | 파일 |
|---|---|
| 6개 Action 편집 원본 | [canine_wolf_combat_v001.blend](Parts/canine_wolf_combat_v001.blend) |
| 6개 클립·스킨·내장 이미지 | [게임용 GLB](Exports/canine_wolf_combat_v001.glb) |
| 세 동작 실제 4방향 영상 | [전체 미리보기](Videos/canine_combat_overview_v001.mp4) |
| 물기 영상 | [보통 속도](Videos/canine_attack_bite_full_v001.mp4) · [0.5배속](Videos/canine_attack_bite_slow_v001.mp4) |
| 피격 영상 | [보통 속도](Videos/canine_hit_react_full_v001.mp4) · [0.5배속](Videos/canine_hit_react_slow_v001.mp4) |
| 사망 영상 | [보통 속도](Videos/canine_death_full_v001.mp4) · [0.5배속](Videos/canine_death_slow_v001.mp4) |
| 재생용 Blender | [물기](Examples/canine_attack_bite_review_v001.blend) · [피격](Examples/canine_hit_react_review_v001.blend) · [사망](Examples/canine_death_review_v001.blend) |
| 사망 마지막 자세 | [고정 Blender](Examples/canine_death_final_pose_v001.blend) · [접지 비교 이미지](Previews/death_ground_contactsheet_v001.png) |
| 물기 기준점 | [고정 참고 Blender](Examples/canine_bite_reference_points_v001.blend) · [좌표 JSON](Specifications/bite_reference_v001.json) |
| 연속 자세 | [물기](Previews/canine_attack_bite_sequence_v001.png) · [피격](Previews/canine_hit_react_sequence_v001.png) · [사망](Previews/canine_death_sequence_v001.png) |
| 확대 | [입안](Previews/bite_mouth_sequence_v001.png) · [사망 관절](Previews/canine_death_joint_sequence_v001.png) · [넘어지는 중 배 쪽 관절](Previews/death_worst_joint_belly_v001.png) |

영상은 실제 스킨 메시를 렌더했다. 정면·실제 오른쪽 측면·후면·쿼터뷰를 동시에 보여주는 고정 검수 무대다. 네 마리 복제·바닥·조명·기준점은 검수용이며 게임 GLB에는 늑대 한 마리만 포함한다. 원샷 영상에는 끝 자세를 더 보여주는 시간이 추가되어 있어 영상 길이와 실제 클립 길이가 다르다. 사망 영상은 시작 자세로 되돌리는 반복을 넣지 않았다.

## 클립과 실제 수치

| 신규 클립 | 프레임(60fps) | 길이 | 끝 자세 |
|---|---:|---:|---|
| canine_attack_bite | 1–55 | 0.90초 | 기존 대기 위상 0 |
| canine_hit_react | 1–37 | 0.60초 | 기존 대기 위상 0 |
| canine_death | 1–109 | 1.80초 | 실제 오른쪽으로 쓰러진 자세, 1.4초부터 정지 |

기존 `canine_idle_relaxed` 3.0초, `canine_walk` 1.2초, `canine_run` 0.8초도 같은 파일에 있다. 세 Action의 키·핸들·범위와 GLB의 기존 애니메이션 입력/출력 값이 원본과 동일함을 검사했다.

- 편집 정점 **2,980**, GLB 정점 **3,470**, 삼각형 **5,808**, 본 **33**.
- 사용 재질 **1**, 1024² PNG **3장**, 최대 **4본** 영향, Action/GLB 클립 각각 **6개**.
- 새 3개는 root 위치·회전 고정, 비반복 전신 동작이다. GLB 재생 방식은 사용하는 게임에서 지정해야 한다.
- 메시 형상·토폴로지·UV·활성 재질·바인드·기존 수정 웨이트 보존. 이번 추가 웨이트 변경은 없다.

설명은 [ANIMATION_SPEC.md](ANIMATION_SPEC.md), 전환/정지 인계는 [HANDOFF.md](HANDOFF.md), 수치·시각 검수와 남은 사항은 [QC_REPORT.md](QC_REPORT.md)에 있다. 기존 파일을 수정하지 않았고 게임 코드·빌드·실행·성능 시험·원격 푸시는 하지 않았다. 다음 제작은 진행하지 않는다.
