# 성인 공용 한손검·기본 검 공격 v001

기존 성인 골격으로 사용하는 **오른손 한손검 1종과 전신 베기 `hum_attack_sword` 1종**을 제작했다. 새 고밀도 원본·새 뼈 없이 게임용으로 만들었으며 사용자 미술·동작 QC 대기 상태다.

기준 문서: [MODELING_GUIDE](../../../../MODELING_GUIDE.md).
기준 조립은 **`Resources/Characters/Human/GameParts_v009/Examples/hum_adult_B_work_assembled_v009.blend`**다. 차분한 얼굴·낮게 묶은 헤어·작업 상의·기본 하의·가죽 신발을 사용한다. 기존 앞치마 레이어 접촉을 이번 시험에 추가하지 않도록 앞치마 없는 B 조합을 선택했다.

## 먼저 볼 자료

- [실제 모델 공격 GIF](Previews/hum_attack_sword_v001.gif)
- [준비→베기→복귀 연속 이미지](Previews/review_attack_sequence_v001.png)
- [검 전체·그립 확대](Previews/review_sword_grip_v001.png)
- [대기→공격→대기 전환 검수](Previews/review_transitions_v001.png)
- [작은 표시 크기](Previews/review_screen_scale_v001.png)
- [GLB 재입력 비교](Previews/review_glb_v001.png)

모든 모델 이미지는 실제 Blender 메시를 Cycles CPU / AgX로 렌더했다. GIF의 재생 뒤 멈춤과 반복은 검수 편의용이다. 공격 클립 자체는 비반복 한 번 베기이며 실제 게임 화면·성능 측정 결과가 아니다.

## 원본과 게임 전달 파일

- [독립 공용 검 Blender](Parts/prop_sword_common_v001.blend)
- [독립 공용 검 GLB](Exports/prop_sword_common_v001.glb)
- [캐릭터·검·공격 Blender](Examples/hum_adult_sword_attack_assembled_v001.blend) — 공격 Action, 1~25프레임
- [대기 전환 검수 Blender](Examples/hum_adult_sword_transition_review_v001.blend) — 검수 Action, 1~57프레임
- [4클립 테스트 GLB](Exports/hum_adult_sword_attack_test_v001.glb)
- [부착 규격](ATTACHMENT_SPEC.md), [애니메이션·전환 규격](ANIMATION_SPEC.md), [코딩 워크 인계](HANDOFF.md)

새 테스트 GLB에는 기존 `hum_idle_relaxed`, `hum_walk_fwd`, `hum_run_fwd`와 새 `hum_attack_sword`가 들어 있다. 검은 `hand.R` 자식인 독립 정적 메시이며 스킨이나 새 뼈가 없다. 캐릭터는 기존 49개 joint의 skin 하나를 유지한다. 검수용 스튜디오·조명·카메라와 전환 검수 Action은 게임 GLB에서 제외했다.

## 수치와 재질

| 구분 | Blender 정점 | GLB 정점 | 삼각형 | 재질 / 이미지 |
|---|---:|---:|---:|---:|
| 독립 한손검 | 704 | 2,901 | 1,384 | 1 / 3 |
| 캐릭터+검 표시 조합 | 395,778 | 452,878 | 781,463 | 10 / 27 |

Blender 조합 수치는 기존 신체 숨김을 적용한 평가 메시 합계다. 가려진 원본 파츠나 검수 바닥은 합계에서 제외한다. GLB 정점은 UV·분할 노멀·탄젠트 경계 때문에 증가한다. 이 수치는 GPU 처리량·draw call·성능 보증이 아니다. 기존 캐릭터의 정점 목표나 토폴로지는 이번에 다시 조정하지 않았다.

검은 대략 **전체 길이 0.93m·가드 폭 0.17m**, 손잡이 지름 약 28mm다. 철제 칼날·가드·칼자루 끝과 갈색 가죽 손잡이를 **512² 공용 아틀라스 세 장**으로 표현한다. Base Color=sRGB, OpenGL +Y Normal / Metallic-Roughness=Non-Color, MR G=거칠기 / B=금속성이다. 같은 아틀라스 안에서 철과 비금속 가죽을 구분한다. 불투명 양면 PBR이며 발광·알파·고밀도 베이크 원본은 없다.

## 동작과 사용 범위

공격은 **30fps, 1~25프레임, 0.8초**, 제자리 전신 베기다. 시작과 끝은 같은 전투 준비 자세다. 시각적 타격 참고점은 **12프레임 / 0.366667초 / 45.833%**이며 게임 피해 판정을 만들거나 변경한 것이 아니다.

기준 문서의 검 공격 0.4초/45%와 비교해 이번에는 준비·칼날 방향·회복을 모델로 검수하기 쉬운 0.8초를 채택했다. 타격 비율은 비슷하지만 길이는 다르다. 코딩 워크에서 0.4초 재생을 원하면 2배속의 보간·접지·읽힘과 실제 판정 시점을 따로 확인해야 한다. 이번에 엔진 재생 속도를 확정하지 않는다.

**기존 세 클립은 평상시의 비무장 동작이다.** 원본 손가락 키를 바꾸지 않았으므로 무기를 든 이동/대기 클립으로 승인한 것은 아니다. 테스트 GLB는 검 부착 노드가 항상 존재한다. 기존 세 클립을 비교할 때는 검 객체를 숨기고, 공격 준비 상태와 공격에만 표시하는 방식을 인계한다. glTF 코어에 애니메이션 가시성 트랙을 추가하지 않았다. 전환 예시는 자세 블렌드 검수이며 검을 꺼내거나 넣는 장비 동작이 아니다.

Blender에서 기존 Action으로 바꿀 때는 기존 클립에 키가 없는 채널이 공격 자세를 이어받지 않도록 **현재 Action 해제→포즈 변환 초기화→대상 Action 선택→해당 프레임 범위 설정** 순서를 사용한다. 원본 세 Action의 키를 채워 넣거나 수정하지 않고 보존하기 위한 편집 절차다. 게임 GLB의 기존 세 클립은 원래의 전체 샘플 채널을 그대로 유지한다.

검수 범위·수치·남은 항목은 [QC_REPORT](QC_REPORT.md)와 Specifications의 원문 기록을 확인한다. 이번 결과를 모든 의복 조합·블렌드·엔진에서 검수 완료한 것으로 해석하지 않는다.

게임 코드·충돌·판정·궤적 효과·콤보·상체 혼합·이동 공격·실내 자산은 제작하지 않았다. 게임 빌드·실행·성능 시험·원격 푸시는 하지 않았다. 다음 제작은 사용자 검수 후 진행한다.
