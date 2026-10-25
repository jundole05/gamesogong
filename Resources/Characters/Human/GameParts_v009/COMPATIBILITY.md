# v009 교체·스키닝·신체 숨김 규격

## 공통 골격과 좌표

기준은 v008 D와 같은 `rig_hum_adult_common_v001`이다. 49개 뼈의 이름·계층·바인드 행렬·성인 비율을 보존한다. 새 뼈, 물리, 천 시뮬레이션, 모프 타깃, 표정 클립을 추가하지 않았다. Blender는 m 단위 +Z 위/+Y 앞/+X 캐릭터 왼쪽이고 GLB는 +Y 위/-Z 앞이다. 단위 또는 축 보정을 중복 적용하지 않는다.

세 클립은 30fps 제자리 동작이다. `hum_idle_relaxed`: 원본 1–91(끝 중복, 재생 1–90), 3초. `hum_walk_fwd`: 1–31(재생 1–30), 1초. `hum_run_fwd`: 1–21(재생 1–20), 2/3초. GLB 시작은 0초이며 Blender 재입력 비교는 30fps의 frame 0부터 맞췄다. 리타게팅이나 손목·엄지 축 수정은 하지 않는다.

## 독립 파츠

| 슬롯 | 객체 | 규칙 |
|---|---|---|
| top | `hum_adult_top_work_game_v009` | 기존 `hum_adult_top_game_v004`와 하나만 선택 |
| apron.waist | `hum_adult_apron_waist_game_v009` | 두 상의와 조합 가능, 독립 장착/제거 |

독립 Blender 파일은 공용 바인드 참조 골격을 내장한다. 조립 예시는 Parts 메시를 상대 경로 링크하고 Armature modifier를 기존 골격 하나에 연결한다. 서로 다른 독립 파일을 들일 때 참조 골격 49개를 캐릭터에 중복 추가하지 않는다. GLB 스킨의 JOINTS 번호를 다른 파일의 번호와 같다고 가정하지 말고 뼈 이름으로 매핑하고 inverseBindMatrices를 유지한다.

기존 신체·머리·헤어·손·하의·신발의 메시와 접합 정점은 변경하지 않았다. 이 파츠들은 기존 버전의 접합 명세를 그대로 사용한다. 의복은 피부와 용접하는 파츠가 아니므로 목·소매 경계에 새 신체 접합 번호를 만들지 않는다. `top_work.json.source_vertex_indices[new_index]`는 새 상의 편집 정점에서 v004 상의 정점으로의 대응이다. 앞치마는 신규 토폴로지이며 `apron_waist.json.section_ids`와 메시의 POINT INT 속성 `garment_section`이 패널·주머니·끈 구역을 구분한다. GLB의 UV/노멀 경계 분할 정점 번호와 Blender 번호는 혼용하지 않는다.

## 작업 상의 신체 가림

기존 원본의 `visible_top_v001` 그룹과 `COVERAGE_top (disable when removed)` modifier는 보존한다. B/D의 조립용 몸통·양팔 메시 복사본에 **가림 전용 비본 그룹** `visible_work_top_v009`만 추가했다. 원래 형상·UV·노멀·본 웨이트는 변경하지 않았다. modifier의 vertex_group 참조만 새 그룹으로 전환한다.

정확한 정점 번호는 [assembly_v009.json](Specifications/assembly_v009.json)의 `coverage` 아래 `visible_ranges_start_inclusive_end_exclusive`다. 각 `[a,b]`는 **a 이상 b 미만**이며 원본 v007 전체 편집 메시 번호다. 그룹값은 1이다. 이름의 visible은 보이게 남길 정점이라는 뜻이며 숨길 목록이 아니다. `coverage_group_member_count`는 다른 의복 가림을 적용하기 전 그룹 정점 수다. 최종 표시 정점은 같은 파일 `combinations.*.blender_visible_counts`와 GLB 수치를 사용한다.

- 몸통: 기존 노출 그룹, 바깥 방향 65mm 이내에 새 상의가 없는 정점, 상부 중앙 앞가슴(z>1.39m, |x|<0.085m, y>0)을 합쳐 목둘레 속 피부가 드러나도록 한다. 하의용 기존 가림은 계속 적용한다.
- 팔: 좌우 elbow 기준 `(±0.351, 0, 1.185)`m, 축 `(±0.124, 0, -0.188)`에 대한 `t = dot(p-elbow,axis)/dot(axis,axis) > 0.23`을 남긴다. 소매 안쪽에 피부가 겹쳐 들어가도록 하고 소매 아래 전완은 정상 노출한다.
- 손·머리·헤어·하의·신발 가림 설정은 기존 것을 유지한다. 신체 전체를 불필요하게 삭제하지 않는다.

Blender에서 B/D→A/C로 바꿀 때는 기존 상의를 표시하고 새 상의를 숨긴 뒤 몸통·양팔의 top MASK 그룹을 `visible_top_v001`로 되돌린다. 상의를 전부 벗길 때는 top MASK를 끈다. 하의/신발 가림은 별도 처리한다.

**테스트 GLB에는 착용 가림 결과가 이미 적용돼 있다.** 상의만 hide해도 잘린 신체가 복원되지 않는다. 런타임 교체는 올바른 가림 변형을 선택하거나 v007 전체 신체와 해당 가림 명세로 구성해야 한다. 이 문서가 엔진 구현을 추가하지는 않는다.

## 허리 앞치마

앞치마는 상의·하의를 숨기지 않는다. 앞치마 객체를 제거/숨겨도 아래 상의와 하의의 형상이 남는다. 별도 신체 가림 그룹은 없다. 기존 상의와 작업 상의 모두 허리 형태가 같도록 유지했다.

앞치마는 두 겹 중앙 주름을 둔 두 패널, 왼쪽 작은 주머니 하나, 허리띠와 짧은 뒤쪽 끈으로 구성한다. 정지 상태 밑단 z=0.79m, 허리끈 z=1.054–1.080m로 무릎 위에 끝난다. 작은 봉제/직물 표현은 공유 텍스처로 처리한다. 동일 기존 골격의 pelvis/thigh/shin와 torso 계열 웨이트를 쓰며 최대 4개 영향을 정규화했다. 앞치마 하부 shin 영향은 최대 약 0.33으로 달리기 무릎을 피한다. 주머니는 해당 패널과 같은 변형을 따른다.

허리끈은 기존 상의의 허리 볼록 외곽에서 약 5–7mm 여유를 두고, 13개 대표 자세에서 기존 4개 몸통 뼈의 웨이트를 피팅했다. 잔여 수치는 `waist_binding_fit_v009.json`에서 확인한다. 피팅 이후 윗 패널을 의도적으로 4mm 앞으로 이동했으므로 그 파일의 초기 위치 잔차를 최종 전체 패널 오차라고 해석하지 않는다.

고정 스킨 방식이므로 실제 천의 관성이나 충돌 시뮬레이션을 제공하지 않는다. 기존 상의 소매와 허리끈의 일부 접촉, 작업 상의 Walk 국소 접촉, 달리기 시 패널이 들리는 모습은 [README QC](README.md)에 명시했다. 쪼그리기·앉기·공격·새 보폭은 후속 검수가 필요하다.

## 재질과 색 변형

작업 상의 기본 재질은 `game_work_top_sand_v009`, 변형은 `game_work_top_slate_v009` / `game_work_top_moss_v009`, 앞치마는 `game_apron_brown_v009`다. 같은 세 2048² PNG를 참조한다. Base Color는 sRGB, normal은 Non-Color의 OpenGL +Y, metallic_roughness는 Non-Color의 R=1/G=roughness/B=0이다. R을 별도 AO로 연결하지 않는다. 직물 표면은 직접 만든 게임용 UV 텍스처이며 고밀도→저밀도 베이크라고 표기하지 않는다.

선형 baseColorFactor는 [palette_v009.json](Specifications/palette_v009.json)에 있다. Blender는 중립 직물×색 계수, GLB는 중립 직물과 PBR baseColorFactor를 내보내 색을 한 번만 적용한다. 색마다 메시/UV/텍스처가 새로 필요한 구조가 아니다. 독립 색 GLB는 교체 편의를 위한 동일 데이터 복사본이며, 런타임은 한 메시와 재질 계수를 재사용할 수 있다.

## 파일 보존과 검수 자료

예시의 상대 링크를 위해 Resources 폴더 구조를 유지한다. 독립 Part는 외부 라이브러리가 없고 이미지가 패킹돼 있으며 GLB는 이미지를 내장한다. 이전 v004–v008과 고밀도 원본/GLB/기준 문서는 수정하지 않았다. 기존 파일 441개 SHA, 여섯 예시의 원래 메시·그룹·본·액션, 세 테스트 GLB의 보존 해시/수치/재입력 검사는 Specifications와 `validation_v009.json`에 기록한다.
