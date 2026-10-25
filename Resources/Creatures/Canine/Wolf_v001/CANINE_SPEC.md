# 개과 공용 규격 canine_medium_common_v001

## 크기·축·바인드

- Blender 5.2.2 LTS, m 단위, 스케일 1. 리그·메시 원점 `(0,0,0)`은 지면의 몸 중심 기준점이다. 메시 바닥은 Z=0이다.
- 정면 +Y, 뒤 -Y, 위 +Z, 실제 오른쪽 +X=`.R`, 실제 왼쪽 -X=`.L`. 정면에서 바라보면 실제 `.R`이 화면 왼쪽에 보인다.
- GLB는 glTF의 Y-up으로 내보냈다. 축 변환은 Blender `(x,y,z)`→glTF `(x,z,-y)`이다. 실제 오른쪽 +X는 그대로이고 정면은 glTF -Z다.
- 어깨 기준점 `(0,0.31,0.80)m`. 가슴의 등선은 주변에서 약 0.82m까지 올라간다. 귀를 포함한 최고 높이 1.125m.
- 전체 경계: X `[-0.205,0.205]`, Y `[-1.170,1.142385]`, Z `[0,1.125]`m. 전체 폭 약 0.410m, 코~꼬리끝 길이 2.312385m. 몸통 길이와 전체 길이를 혼동하지 않는다.
- 자연스럽게 네 발로 서 있는 상태가 바인드이자 이번 중립 자세다. 발 지지 중심: 앞 `(±0.15,0.37993,0)`, 뒤 `(±0.15,-0.44507,0)`m. 각 발 바닥 루프 32정점은 모두 Z=0.
- 리그 `rig_canine_medium_common_v001`, Armature data `canine_medium_common_v001`, 메시 `canine_wolf_base_v001`. 메시/리그 객체 변환은 단위 상태다.

기존 성인 리그의 역전된 좌우 ID를 가져오지 않았다. 새 개과 리그의 실제 좌우는 모든 측면 본의 head X 부호로 검사했다. 인간 리그와 이름을 자동 대조해 리타게팅하지 않는다.

## 본 구성 — 33개

```text
root
└─ pelvis
   ├─ spine_01
   │  └─ chest
   │     ├─ neck_01
   │     │  └─ neck_02
   │     │     └─ head
   │     │        ├─ jaw
   │     │        ├─ ear.R
   │     │        └─ ear.L
   │     ├─ scapula.R → fore_upper.R → forearm.R → paw_fore.R → toes_fore.R
   │     └─ scapula.L → fore_upper.L → forearm.L → paw_fore.L → toes_fore.L
   ├─ thigh.R → shin.R → metatarsal.R → paw_hind.R → toes_hind.R
   ├─ thigh.L → shin.L → metatarsal.L → paw_hind.L → toes_hind.L
   └─ tail_01 → tail_02 → tail_03
```

앞다리는 견갑→상완→전완→앞발목/앞발→발가락, 뒷다리는 고관절→무릎(stifle)→뒷발목(hock)→중족/발→발가락 흐름이다. 뒤로 돌출된 낮은 관절은 무릎이 아니다. 발가락은 발별 1본으로 묶었고 개별 발가락 본은 없다.

몸 중앙 11본(루트·몸통/목/머리/턱·꼬리), 귀 2본, 양 앞다리 10본, 양 뒷다리 10본이다. 정확한 head/tail/parent는 `Specifications/bones_v001.csv`와 `construction_v001.json`에, 바인드 행렬은 `blender_roundtrip_v001.json`의 `source_bind_matrices`에 있다. 본의 local Y는 head→tail이며 local X는 가능한 범위에서 세계 +X를 평면 투영해 정렬했다. 임의로 roll을 다시 계산하면 검수 포즈의 축 해석이 달라진다.

`Parts/canine_medium_common_v001.blend`는 동일한 골격만 남긴 독립 원본이다. 메시·재질·이미지·애니메이션 없이 같은 33본과 바인드 규격을 재사용할 수 있다.

## 스키닝

- Armature modifier의 선형 스키닝. Preserve Volume/이중 사원수에 의존하지 않는다. 본당 제약·IK·드라이버·물리·런타임 보정은 없다.
- 최대 4개 본 가중치, 합계 1. 골격에 포함된 본 이름의 그룹만 변형에 사용한다. `region_*` 그룹은 부위 선택용이며 추가 본이 아니다.
- 몸통과 다리, 목·두개·위 주둥이, 꼬리는 용접된 연속 표면이다. 턱·귀·눈·코·발톱·간단한 입안은 필요한 닫힌 메시 성분으로 같은 메시 객체에 포함했다. 공중에 구형 관절 덩어리를 이어 붙이지 않았다.
- 어깨·팔꿈치·무릎·발목은 인접 본 사이를 혼합하고 발 앞쪽은 발가락 본으로 이동한다. 눈·코·위 치아는 head, 아래턱·혀·아래 치아는 jaw를 따른다. 귀 뿌리는 head에서 ear로 연결한다.
- 네 발의 짧은 발톱 16개와 양 앞다리 안쪽의 작은 며느리발톱 2개가 있다. 앞발목 위의 어두운 작은 성분은 의도한 발톱이며 피부 구멍이 아니다.
- 바인드 포즈와 본 위치를 바꾸려면 같은 계열로 간주하기 전에 스키닝·접지·변형을 다시 검수한다. 다른 체형·종을 그대로 끼우는 범용 자동 호환을 보장하지 않는다.

## 후속 교체 범위

이번에는 전신을 파츠로 잘게 분리하지 않았다. `region_ear.R/.L`, `region_tail`, `region_jaw` 및 나머지 `region_*`로 부위를 선택할 수 있다.

`Specifications/construction_v001.json`의 `attachment_loops`는 이번 편집 메시 기준 정점 번호와 실제 XYZ를 기록한다. `ear_root.R/.L`, `tail_root`, `jaw_hinge_boundary`, `fore/hind_body_branch.R/.L`, `fore/hind_paw_contact.R/.L`가 있다. 정점 번호는 **GLB 번호가 아니다.** GLB는 UV 경계에서 분리되므로 대응할 때 위치·UV·웨이트도 확인한다. `bone_weights`와 `vertex_regions`는 같은 편집 정점 순서다.

- 귀: 닫힌 별도 성분이다. 기존 귀 성분을 제거하고 뿌리 위치·head/ear 혼합을 맞춘 뒤 새 귀로 교체한다. 기존 귀 위에 중복 배치하지 않는다.
- 꼬리: 몸통과 용접되어 있다. `tail_root` 루프를 공유하는 형상을 교체하고 경계 위치·웨이트·노멀을 유지한다. 단순히 region_tail 전체를 삭제하면 경계가 없어질 수 있으므로 루프를 보존한다.
- 턱: jaw 힌지와 중립 입맞춤을 유지한다. 치아·혀도 함께 교체하거나 기존 성분과의 간섭을 확인한다.
- 다른 개과 체형은 이 계열 규격을 출발점으로 사용할 수 있다. 다리 길이·몸통 비율이 달라지면 새 바인드/스키닝 검수가 필요하다. 다른 종·체형·색 변형은 이번에 만들지 않았다.

## 재질·텍스처

`mat_wolf_graybrown_game_v001` 1개, 불투명, metallic=0, 양면 비활성(닫힌 면의 바깥쪽이 앞면), 알파 블렌딩·털 카드 없음. 큰 색 구분은 회갈색 털, 어두운 등, 밝은 배/턱, 짙은 코와 발바닥이다.

| 텍스처 | 색 공간·채널 |
|---|---|
| wolf_graybrown_basecolor_v001.png | sRGB, RGB 색만. 고유 조명·그림자·AO를 굽지 않음 |
| wolf_graybrown_normal_v001.png | Non-Color, tangent-space +Y/OpenGL, 잔털 표면 |
| wolf_graybrown_metallicroughness_v001.png | Non-Color, R=1(미사용), G=roughness, B=0(metallic) |

세 장 모두 1024², PNG, 불투명이다. 고밀도 메시를 만들지 않고 **동일 게임 메시의 편집 색상 속성과 작은 표면 노드**를 UV 텍스처로 출력했다. 실제 잔털 가닥/솜털 지오메트리는 없다. 원본에 `wolf_surface_authoring_v001` 재질과 색상 속성을 보존했으며 활성 슬롯은 게임용 이미지 PBR이다. 원본은 이미지 패킹, GLB는 내장 이미지라 외부 셰이더나 제작 스크립트 없이 열린다.

## 정지 포즈와 경관

`Specifications/static_poses_v001.json`은 검수한 본별 축·각도·local quaternion을 기록한다. Neutral을 포함한 6포즈는 별도 객체에 고정되어 있고 키프레임/Action/전환 클립이 아니다. 몸통 위치를 움직이는 root motion도 없다. 굽힌 다리의 발이 드는 것은 의도한 진단 자세다.

성인 기준은 `Resources/Characters/Human/Combat/SwordBasic_v004/Examples/hum_adult_sword_free_arm_relaxed_v004.blend`다. 경관 예시는 이 파일의 보이는 인물과 검을 변형 없이 링크했다. 집·식생·바위·흙도 기존 파일 링크이며 새 늑대만 지면 -0.25m에 내려 배치했다. 참조 경로·배치는 `Specifications/scale_scene_v001.json`에 기록했다. 기존 성인의 Action은 링크 참조에 남아 있으나 새 개과 Action은 없다.
