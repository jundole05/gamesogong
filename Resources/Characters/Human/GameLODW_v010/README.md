# 성인 월드 표시용 메시(LODW) v010 — 진행 중

요청: [REQ-001](../../../../docs/modeling-requests/REQ-001_player_lodw_sprint_dodge.md). 기준: [MODELING_GUIDE 4.5절](../../../MODELING_GUIDE.md), [3D 전환 계획](../../../../docs/3D_TRANSITION_PLAN.md).

**현재 상태: 머리 1개 시범 제작.** 방식과 품질을 사용자가 확인한 뒤 나머지 파츠로 확장한다. 기준 조립 `Combat/HitDeath_v001/Parts/hum_adult_hit_death_v001.blend`와 이전 Resources 파일은 수정하지 않았다.

## 제작 방식

공정은 저장소의 [tools/blender/make_lodw_part.py](../../../../tools/blender/make_lodw_part.py)로 재현한다. 파츠별 설정은 `Specifications/*_lodw_config_v010.json`에 있다.

1. 기준 조립을 열고 원본(LOD0) 파츠를 복제한다. 원본 파일은 저장하지 않는다.
2. 접합 경계 정점(머리는 `join_head_torso` 32개)에 닿는 면은 고정하고, 나머지를 좌우 대칭 축소한다.
3. 접합 정점 위치를 원본과 대조하고 표식 그룹을 다시 지정한다.
4. 매끈한 음영으로 바꾼 뒤, 접합 정점만 원본 커스텀 노멀을 전달해 짝 파츠와의 음영 경계를 맞춘다.
5. 변형 뼈 웨이트를 정점당 최대 4개로 제한하고 합 1로 정규화한다.
6. 원본과 LODW를 **연결된 섬 단위로 짝지어** 굽는다. 기본색(DIFFUSE 색), 탄젠트 공간 노멀(OpenGL +Y), 거칠기를 1024²로 굽는다. 눈꺼풀·귀처럼 1~2mm 간격으로 겹친 섬이 서로의 표면을 잘못 맞히지 않게 하기 위해서다. 가장자리는 8텍셀 확장한다.
7. MR 이미지는 glTF 규약(G 거칠기, B 금속도)으로 묶는다. 원본에서 일정한 R과 금속도는 원본 값을 그대로 쓴다.
8. 리그와 LODW만 남긴 파츠 Blender와 파츠 GLB를 저장한다.

## 머리 시범 결과

대상: 차분한 주민 머리 `hum_adult_head_resident_calm_game_v008` → `hum_adult_head_resident_calm_lodw_v010`

| 항목 | LOD0 | LODW |
|---|---:|---:|
| 삼각형 | 83,320 | **4,802** (목표 5,000) |
| 편집 정점 / GLB 정점 | 42,014 / 46,355 | 2,508 / 3,710 |
| 연결된 섬 | 22 | 22 (모두 유지) |
| 텍스처 | 2048² × 3 | **1024² × 3** |
| 정점당 뼈 영향 | 최대 3 | 최대 3, 합 오차 7e-8 |
| 목 접합 정점 | 32 | 32, 위치 오차 0 |

- 섬 짝짓기: 22쌍, 짝 섬 표면까지의 평균 거리 최대 0.59mm.
- 얇은 삼각형(최소 내각 5° 미만): 842개. 그중 729개는 목 링을 지키려고 원본 면을 그대로 고정한 목 접합 띠(높이 1.48~1.50m)에 있다. 원본의 얼굴 본체 섬에도 762개가 있다. 축소가 만든 것은 눈·입 주변 약 110개이며 면적 중앙값 0.6mm²다. 목 띠는 몸통 LODW 제작 때 함께 검토한다.
- GLB 재입력: 메시 1개, 관절 49개, 재질 1개, 내장 이미지 3장. 속성 POSITION·NORMAL·TEXCOORD_0·TANGENT·JOINTS_0·WEIGHTS_0. 애니메이션 없음(파츠 파일).
- 금속도는 원본 전체가 0이라 0으로 둔다. MR의 R 채널은 원본과 같은 1.0이다.

### 미리보기

- [확대 비교](Previews/head_lodw_closeup_v010.png): 위에서부터 정면, 게임 각도(yaw 135°, pitch 30°), 측면. 열은 왼쪽부터 LOD0, LODW, LODW 와이어프레임.
- [게임 카메라 비교](Previews/head_lodw_game_camera_v010.png): 대기 첫 프레임, 직교, pitch 30°, 55.15px/m. 위 줄은 줌 1.0, 아래 줄은 1.5. 각 줄 왼쪽이 LOD0 머리, 오른쪽이 LODW 머리이며, 나머지 파츠는 원본이다. 화면 픽셀을 4배로 확대해 보였다.

Blender 5.2.2 LTS / Cycles CPU 48샘플 / AgX로 렌더했다. 게임 화면이나 성능 측정 결과는 아니다.

### 파일

- [파츠 Blender](Parts/hum_adult_head_resident_calm_lodw_v010.blend): 공용 리그 + LODW 머리, 텍스처 패킹
- [파츠 GLB](Exports/Parts/hum_adult_head_resident_calm_lodw_v010.glb)
- [텍스처](Textures/): `hum_head_lodw_v010_basecolor`(sRGB), `_normal`(선형, OpenGL +Y), `_metallic_roughness`(선형, G 거칠기 / B 금속도)
- [제작 설정](Specifications/head_lodw_config_v010.json), [제작 수치](Specifications/head_lodw_v010.json), [GLB 재입력 검사](Specifications/head_lodw_glb_check_v010.json), [렌더 설정](Specifications/head_render_config_v010.json)

### 아직 하지 않은 것

- **피부 공유 텍스처 세트:** 요청서는 머리·노출 신체·양손이 재질 1개를 공유하도록 정했다. 이번 시범은 머리 전용 1024² 세트다. 신체·손 LODW를 만들 때 세 파츠의 UV를 한 세트로 다시 배치하고, 같은 공정으로 원본에서 다시 굽는다.
- 몸통과 맞춘 목 접합 확인(음영 경계 포함), 애니메이션 중 변형 확대 검수.
- 게임 내 표시와 성능 측정은 코드 작업과 사용자 확인 대상이다.

## 다시 만들기

```
blender -b Resources/Characters/Human/Combat/HitDeath_v001/Parts/hum_adult_hit_death_v001.blend --python tools/blender/make_lodw_part.py -- Resources/Characters/Human/GameLODW_v010/Specifications/head_lodw_config_v010.json
blender -b Resources/Characters/Human/Combat/HitDeath_v001/Parts/hum_adult_hit_death_v001.blend --python tools/blender/render_lodw_compare.py -- Resources/Characters/Human/GameLODW_v010/Specifications/head_render_config_v010.json
blender -b --factory-startup --python tools/blender/check_glb_part.py -- Resources/Characters/Human/GameLODW_v010/Exports/Parts/hum_adult_head_resident_calm_lodw_v010.glb Resources/Characters/Human/GameLODW_v010/Specifications/head_lodw_glb_check_v010.json
```

설정 파일의 출력 경로는 `C:/GitGit/gamesogong` 기준 절대 경로다.
