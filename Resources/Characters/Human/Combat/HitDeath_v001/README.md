# 성인 공용 피격·사망 v001

기준 문서: `C:\GitGit\gamesogong\Resources\MODELING_GUIDE.md`.

사용한 기준 조립: `C:\GitGit\gamesogong\Resources\Characters\Human\Combat\SwordBasic_v004\Examples\hum_adult_sword_free_arm_relaxed_v004.blend`.

새 전신 동작은 `hum_hit_react`(0.6초)와 `hum_death`(2.0초)다. 사망은 검을 피하도록 빈손인 **실제 오른쪽 +X**으로 무너지고, 1.5~2.0초 동안 마지막 자세를 유지한다. 골반·몸통·기존 관절의 키만 사용하며 root와 장비 부착은 고정한다.

## 열어 볼 파일

- [전체 Action 편집 원본](Parts/hum_adult_hit_death_v001.blend)
- [게임용 GLB](Exports/hum_adult_hit_death_test_v001.glb)
- [피격 재생 예시](Examples/hum_hit_react_playback_v001.blend)
- [사망 재생 예시](Examples/hum_death_playback_v001.blend)
- [사망 최종 자세 고정 예시](Examples/hum_death_final_pose_v001.blend)
- [피격 보통 영상](Videos/hum_hit_react_normal_v001.mp4) / [0.5배 영상](Videos/hum_hit_react_slow_v001.mp4)
- [사망 보통 영상](Videos/hum_death_normal_v001.mp4) / [0.5배 영상](Videos/hum_death_slow_v001.mp4)
- [검수 영상 모음](Videos/human_hit_death_overview_v001.mp4)
- [클립 규격](ANIMATION_SPEC.md), [전환·호환](TRANSITIONS.md), [기존 검 부착](EQUIPMENT_SPEC.md), [검수 결과](QC_REPORT.md), [파트 수치](ASSET_STATS.md)

편집 원본은 캐릭터·검만 포함한다. 예시의 바닥·조명·카메라는 검수 전용이며 게임 GLB에는 없다. 텍스처는 `Textures/`에 제공하며 Blender에도 패킹했다. 기존 라이브러리를 새 파일 안에 로컬화했으며, 이전 원본을 수정하지 않았다.

## 기존 동작과 무장 기준 자세

원본의 게임 Action 네 개와 기존 검수 Action 한 개를 모두 보존했다. Blender와 GLB는 **총 7개 클립(게임 6개 + 기존 QC 1개)**을 포함한다. `qc_idle_free_arm_relaxed_v004`는 자동 상태 선택에서 제외할 기존 검수용 클립이다.

원래 대기·이동은 비무장 손가락 자세다. 검을 계속 쥐라는 조건을 함께 지키기 위해 신규 두 동작의 기준은 **대기 위상 0의 몸·다리·빈팔 + 승인된 검 공격 첫 자세의 검 든 팔·손 그립**으로 구성했다. 피격의 양 끝과 사망 시작은 이 무장 기준 자세가 같다. 비무장 idle 전체와 손가락까지 동일하다는 뜻은 아니다. 기존 idle/이동/공격을 수정하거나 새 무장 idle을 추가하지 않았다. 전환 시 처리할 차이는 `TRANSITIONS.md`에 명시했다.

원래 착용 GLB의 표시 메시·UV·노멀 분리·재질·텍스처·바인드·기존 4개 게임 클립을 그대로 두고 신규 2개와 원본 QC 클립의 트랙만 추가했다. MASK 재적용으로 내보내기 경계가 달라지는 일을 피한 구성이다. 근거는 `Specifications/glb_geometry_preservation_v001.json`에 있다.

이번에는 신규 게임 동작 두 개와 검수 자료만 제작한다. 게임 코드·충돌·판정·상태 머신·래그돌·장비 해제·게임 빌드/실행/성능 시험은 포함하지 않는다. 다음 제작은 사용자 검수 뒤에 진행한다.
