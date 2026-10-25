# 성인 공용 작업 상의·허리 앞치마 v009

게임용 작업 상의와 독립 허리 앞치마를 제작했다. 작업 상의는 낮게 열린 목둘레, 팔꿈치 아래 걷어 올린 소매, 모래색 천으로 기존 청록색 상의와 구별한다. 앞치마는 짧은 두 겹 중앙 주름, 주머니 하나, 허리끈과 짧은 뒤쪽 끈을 갖는다. **제작물 제공 완료, 사용자 외형 검수 및 아래 남은 QC 확인 대기** 상태다.

기준은 [MODELING_GUIDE](../../../MODELING_GUIDE.md)와 v008의 `hum_adult_D_calm_tied_assembled_v008.blend`다. 머리·헤어는 v008 D 그대로이며 A–D는 이번 문서에서 의복 조합을 뜻한다. 새 고밀도 원본 단계 없이 게임용으로 제작했고 이전 Resources 파일 441개의 SHA-256 일치를 확인했다.

## 먼저 볼 자료

- [네 의복 조합 실제 렌더](Previews/review_four_full_v009.png)
- [대기·걷기·달리기 비교](Previews/review_motion_v009.png)
- [목깃·소매·허리·주머니·달리기 확대](Previews/review_details_v009.png)
- [모래색·청회색·이끼색](Previews/review_palette_v009.png)
- [작은 표시 크기 비교](Previews/review_screen_scale_v009.png)
- [최종 GLB 재입력 실제 렌더](Previews/review_glb_v009.png)

렌더는 Blender 5.2.2 LTS / Cycles CPU / AgX, 동일 조명과 카메라로 실제 메시를 촬영했다. 게임 화면이나 성능 측정 결과는 아니다. 검수 확대에서는 소매 주름과 앞치마의 달리기 형태를 함께 확인한다.

## 파츠와 원본

| 새 파츠 | Blender 편집 정점 | 독립 전체 GLB 정점 | 삼각형 | 조립 GLB 표시 정점 |
|---|---:|---:|---:|---:|
| 작업 상의 | 41,824 | 47,336 | 83,656 | 47,336 (B/D) |
| 허리 앞치마 | 29,570 | 32,090 | 59,120 | 32,090 (C/D) |

UV·노멀·탄젠트 경계 때문에 GLB 정점이 편집 정점보다 많다. 앞치마는 충분한 밀도이므로 5만을 채우려는 추가 분할을 하지 않았다. 새 두 파츠는 각각 단일 재질·세 공용 이미지·최대 4개 본 영향이다. 파츠 자체에는 숨김을 적용하지 않았으며 전체 형상과 착용 표시 수치가 같다.

- [작업 상의 원본](Parts/hum_adult_top_work_game_v009.blend), [독립 GLB](Exports/Parts/hum_adult_top_work_game_v009.glb)
- [허리 앞치마 원본](Parts/hum_adult_apron_waist_game_v009.blend), [독립 GLB](Exports/Parts/hum_adult_apron_waist_game_v009.glb)
- [청회색 상의 GLB](Exports/Parts/hum_adult_top_work_game_v009_slate.glb), [이끼색 상의 GLB](Exports/Parts/hum_adult_top_work_game_v009_moss.glb)

독립 Blender 원본은 외부 라이브러리 없이 열리고 텍스처가 패킹돼 있다. 독립 GLB는 공용 49개 뼈의 바인드 참조를 포함한 스킨 파츠이며 애니메이션은 없다. 실제 조립 시 공용 골격 한 개에 연결한다.

## 조립과 테스트 GLB

| 조합 | Blender 예시 | 세 클립 GLB |
|---|---|---|
| A · 기존 상의 / 없음 | [A](Examples/hum_adult_A_basic_assembled_v009.blend) | v008 D 기존 GLB를 그대로 기준으로 사용 |
| B · 작업 상의 / 없음 | [B](Examples/hum_adult_B_work_assembled_v009.blend) | [B 테스트](Exports/hum_adult_B_work_test_v009.glb) |
| C · 기존 상의 / 앞치마 | [C](Examples/hum_adult_C_basic_apron_assembled_v009.blend) | [C 테스트](Exports/hum_adult_C_basic_apron_test_v009.glb) |
| D · 작업 상의 / 앞치마 | [D](Examples/hum_adult_D_work_apron_assembled_v009.blend) | [D 테스트](Exports/hum_adult_D_work_apron_test_v009.glb) |

추가 색 조립: [청회색](Examples/hum_adult_B_work_slate_assembled_v009.blend), [이끼색](Examples/hum_adult_B_work_moss_assembled_v009.blend). 색 변형은 같은 메시·UV·세 텍스처에 재질 색 계수만 바꾼다. 별도 색 텍스처나 `KHR_materials_variants` 확장은 사용하지 않았다.

| 조합 | Blender 표시 정점 | GLB 표시 정점 | 삼각형 | 재질 / 이미지 |
|---|---:|---:|---:|---:|
| A · 기존 상의 / 앞치마 없음 | 377,983 | 433,763 | 744,937 | 9 / 24 |
| B · 작업 상의 / 앞치마 없음 | 395,074 | 449,977 | 780,079 | 9 / 24 |
| C · 기존 상의 / 앞치마 | 407,553 | 465,853 | 804,057 | 10 / 27 |
| D · 작업 상의 / 앞치마 | 424,644 | 482,067 | 839,199 | 10 / 24 |


합계는 숨김을 적용한 실제 표시 메시 합산이며, GPU 정점 호출 횟수나 draw call 측정치는 아니다. 재질/이미지는 파일 내부 리소스 개수다. 기존 상의를 재사용하는 C에는 기존 상의 이미지와 새 직물 이미지 3개가 함께 필요하다. 상의를 바꾸는 B/D는 사용하지 않는 기존 상의 리소스를 제외했다.

세부 파츠별 표시 수치는 [CSV](Specifications/part_counts_v009.csv), [전체 GLB 수치](Specifications/glb_export_v009.json), [Blender 표시 수치와 가림](Specifications/assembly_v009.json)에 있다. 원본/전체/가림 뒤 정점은 서로 구분한다.

## 확인한 내용

- 기존 성인 49개 뼈·부모 계층·바인드 행렬을 유지했다. 여섯 Blender 예시에서 기존 메시 좌표·토폴로지·분할 노멀·원래 버텍스 그룹/본 웨이트와 세 액션의 키·핸들이 기준과 일치한다.
- 세 테스트 GLB의 기존 애니메이션 입력/출력 및 채널 해시가 원본과 같다. 교체하지 않은 파츠의 속성·인덱스·재질·이미지 해시도 보존했다.
- 세 GLB 재입력 후 총 143개 정수 프레임의 49개 스킨 행렬을 비교했다. 최대 성분 오차는 약 0.00000143이다.
- 대표 13자세에서 새 상의 대 표시 몸통·양팔·양손·묶은 헤어, 앞치마 대 하의·양손의 삼각형 표면 교차는 0이다. 소매 아래 팔과 낮은 목둘레의 피부가 보이며 기존 숨김 그룹은 보존한다.
- 앞치마 대 두 상의·하의는 Idle 181 / Walk 61 / Run 41, 합계 283개의 반 프레임 자세를 검사했다. 하의와의 교차는 모두 0이다. 새 파츠는 루프 시작/끝 정점 차이 0, root 이동 차이 0이다.
- 새 두 파츠는 경계/비다양체/퇴화 삼각형 0, 정규화된 최대 4개 본 영향을 확인했다. 공유 PNG와 GLB 내장 이미지의 RGB 픽셀도 일치한다.

검수는 표본 기반 메시 검사와 정지 렌더다. 모든 가능한 시점·블렌드·새 동작에 대한 무관통 보증이나 엔진 성능 시험은 수행하지 않았다.

## 남은 QC — 새 문제와 기존 문제 구분

| 구분 | 상태 및 확인 위치 |
|---|---|
| 새 레이어 접촉 | C의 기존 소매와 새 허리끈이 Idle/Walk 일부에서 교차한다. 클립별 최대 삼각형 쌍은 47 / 669 / 0이다. D는 Walk 일부의 소매–허리끈 접촉이 남으며 최대 208쌍, Idle/Run은 0이다. 이는 관통 깊이나 픽셀 면적이 아니며 좌우 허리 부근의 국소 문제다. `C_basic_apron_waist_walk.png`, `D_work_apron_waist_walk.png` 참고. 이 조합을 무관통 승인 상태로 표시하지 않는다. |
| 기존 소매 움직임 | 기준 청록색 상의 자체도 대표 Idle/Walk에서 소매–몸통 자체 교차가 있었다(각 390, 424/558쌍). 원본 상의·기존 클립을 변경하지 않았기 때문에 이 부분은 보존했다. 새 앞치마 접촉은 별도 신규 레이어 QC로 기록한다. |
| 새 앞치마 달리기 형태 | 새 뼈·물리 없이 기존 pelvis/thigh/shin 영향으로 패널이 무릎 위로 들린다. 무릎을 피하지만 극단 달리기에서 한 패널이 앞으로 펼쳐지는 표현은 사용자 외형 QC 대상이다. 주머니도 같은 패널 웨이트를 따른다. 확대 렌더에서 확인한다. |
| 새 소매 주름 | 걷어 올린 부분의 압축된 주름은 근접에서 강하게 보인다. 소매 아래 검은 선은 안쪽 두께/그림자이며, 거친 주름의 정도는 사용자 미술 QC 대상이다. |
| 기존 목깃 | 기존 청록색 상의의 목깃–신체 겹침은 A/C에 유지한다. 작업 상의는 낮은 목둘레로 별도 검수했다. |
| 기존 접지 | 기존 신발의 보간 접지 오차(걷기 약 -0.473mm, 달리기 약 -5.883mm)는 이번에 수정하지 않았다. 신발·클립·하의 형상과 웨이트가 유지됐다. |

표면 중첩 방지를 위해 앞치마 중앙 패널은 약 3mm 층 차이와 윗부분 4mm 여유를 뒀다. 달리기 확대와 허리 확대에서 검수했다. 엔진의 깊이 버퍼·그림자·노멀 표시에서 발생할 수 있는 차이는 코딩 워크에서 확인한다.

## 규격과 인계

- [교체·스키닝·신체 숨김 규격](COMPATIBILITY.md)
- [코딩 워크용 파일과 시험 순서](HANDOFF_3D_TEST.md)
- [전체 자세 교차 검수](validation_v009.json)
- [Blender 원본 보존 검사](Specifications/blender_preservation_v009.json)
- [441개 파일·텍스처 검사](Specifications/file_texture_audit_v009.json)

이번 범위는 두 공용 의복, 색 변형, 네 조립, 세 테스트 GLB, 렌더·수치·규격 문서까지다. Resources 외부 코드를 수정하지 않았고 게임 빌드·실행·성능 시험·원격 푸시는 하지 않았다. 다음 에셋은 사용자 검수 후 진행한다.
