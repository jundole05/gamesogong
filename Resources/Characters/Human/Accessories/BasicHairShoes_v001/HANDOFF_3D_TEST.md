# 코딩 워크 인계 — 헤어·신발 조립 예시 v001

새 테스트 GLB:

`C:\GitGit\gamesogong\Resources\Characters\Human\Accessories\BasicHairShoes_v001\Exports\hum_adult_hair_shoes_test_v001.glb`

기존 `Animations/Locomotion_v001/hum_adult_walk_run_test_v001.glb`는 보존했다. 이번 외형을 시험하려면 위 별도 파일을 읽는다. 캐시나 실행 폴더 사본도 새 경로에 맞춘다. 기존 대기·걷기·달리기 클립 이름과 골격 규격은 같다.

| 항목 | 값 |
|---|---|
| 형식·축 | glTF 2.0 GLB, m, +Y 위·정면 -Z |
| 스킨 | skin 1개·joint 49개, 기존 성인 표준 바인드 |
| 표시 메시 | 신체·상의·하의·헤어·좌우 신발, 6개 |
| 면 수 | 19,156삼각형 |
| 재질 | 9개·primitive 13개, 단순 PBR |
| 대기 | `hum_idle_relaxed`, 3초, 이동 0m/s |
| 걷기 | `hum_walk_fwd`, 1초, 기준 1.15m/s |
| 달리기 | `hum_run_fwd`, 약 0.666667초, 기준 3m/s |
| 이동 책임 | 세 클립 모두 제자리. 캐릭터 전체 이동은 게임이 처리 |

외부 이미지·버퍼·압축 디코더가 필요하지 않다. 선택적 `KHR_materials_specular`는 헤어 반사 조절에 사용하며 필수 확장은 없다. 미지원 렌더러에서는 기본 PBR로 표시될 수 있다. 기존 의복의 Blender 절차 노멀은 이 GLB에 없다.

클립은 이름으로 찾고 기존 로더의 노드 계층·inverse bind matrices·쿼터니언 보간 규칙을 적용한다. Blender의 축 변환을 다시 적용하지 않는다. 골격·모델의 위치나 높이를 보정용 상수로 옮기지 않는다. 기존 [대기·이동 전환 참고](../../Animations/Locomotion_v001/IDLE_TRANSITIONS.md)도 그대로 적용한다.

헤어·좌우 신발은 별도 메시다. 전체 신체는 가려진 발·발목을 제외해 합쳤기 때문에 신발 노드를 숨기는 것만으로 맨발이 복원되지는 않는다. 부위 교체는 [호환 규격](COMPATIBILITY.md)을 읽는다. 이번에는 현재 조합의 외형·동작·발목을 시험하고 런타임 장착 시스템 전체로 범위를 넓힐 필요는 없다.

Blender 원본과 GLB 재불러오기에서 세 클립과 접지를 확인했다. 신발이 추가한 접지 오차는 수치 오차 수준이며 기존 달리기의 보간 중 약 6mm 침범은 유지된다. 실제 게임 빌드·실행과 GPU 성능·렌더 결과 검증은 하지 않았다. 이번 모델링 작업에서 게임 코드를 변경하지 않았다.
