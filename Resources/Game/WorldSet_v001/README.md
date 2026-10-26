# 게임용 월드 리소스 세트 v001

본 게임의 3D 월드 패스([CODE-001](../../../docs/coding-requests/CODE-001_player_3d_in_game.md))에 넣을 수 있게 지금까지 만든 리소스를 정리했다. 게임 코드는 이 폴더의 **[매니페스트](world_set_manifest_v001.json)** 하나로 경로·크기·원점·재질·클립과 게임 대응 정보를 읽는다. 연결 작업은 [CODE-002](../../../docs/coding-requests/CODE-002_world_set_in_game.md)다.

**상태: 패키징 완료.** 늑대·나무·바위·풀·흙 지면은 원본 GLB가 이미 게임 규격 안이라 그대로 쓰고, 오두막만 게임용으로 다시 만들었다. 원본 리소스는 수정하지 않았다. 각 원본의 미술 검수(사용자 QC)는 여전히 대기 상태다.

## 리소스

| 키 | 대체하는 게임 요소 | 삼각형 | primitive | 크기(가로×앞뒤×높이 m) | 파일 |
|---|---|---:|---:|---|---|
| `player_adult_sword` | 플레이어 (CODE-001) | 31,634 | 7 | 0.58×0.97×1.74 (검 포함) | GameLODW_v010 |
| `wolf` | 몬스터 3종(점액체·그림자·큰 그림자) | 5,808 | 1 | 0.41×2.30×1.14 (꼬리 포함) | WolfCombat_v001 |
| `tree_broadleaf` | 나무 타일 | 5,932 | 2 | 5.34×4.75×5.60 | StarterVegetation_v001 |
| `rock_fieldstone` | 바위 타일 (약초 표식·잔해 임시) | 524 | 1 | 1.08×0.86×0.68 | RockSoil_v001 |
| `grass_clump` | 풀밭 장식(새로 추가) | 120 | 1 | 0.51×0.59×0.38 | StarterVegetation_v001 |
| `soil_tile_2m` | 길 타일 지면 재질 | 2 | 1 | 2×2 평면 | RockSoil_v001 |
| `cottage_4x4` | 마을 건물(공방·진료소 등) | 20,052 | **5** | 4.55×4.80×4.27 | **이 폴더 Exports** |
| `cottage_4x6` | 큰 마을 건물(빵집·숙소) | 26,168 | **5** | 4.55×6.80×4.27 | **이 폴더 Exports** |

- 축: GLB는 Y-up, 모델 정면 -Z, 원점은 지면(오두막은 바닥 중심, 기단이 지면 아래 0.25m까지 묻힘). 1m = 1타일.
- 텍스처는 모두 1024² 이하, GLB 안에 들어 있다.
- 나무 잎과 풀은 같은 재질(`veg_foliage_atlas_v001`)이라 함께 묶어 그릴 수 있다. 나무는 잎이 별도 재질이라 플레이어 근처에서 잎만 반투명하게 할 수 있다.
- 늑대의 게임 대응(종류별 크기·임시 색조, 클립 대응, 기준 속도, 물기 접촉 시점)과 나무·바위·풀의 권장 크기·회전 범위, 오두막의 마을색 적용 재질은 매니페스트의 각 항목에 있다.

## 오두막 게임용 처리

원본 키트 GLB는 부품(벽·지붕·기둥 등)을 노드마다 따로 배치해 집 한 채가 primitive 23개(그리기 23회)였다.

- 모든 부품을 한 메시로 합쳐 **재질별 primitive 5개**(목재·철물·석재·회벽·지붕)로 줄였다. 형상·UV·재질·텍스처는 그대로다.
- 원점을 집 모서리에서 **바닥 면적 중심**으로 옮겼다. 게임은 건물을 위치 중심으로 배치한다.
- 원본과 같은 카메라로 렌더해 비교한 평균 픽셀 차이는 4×4 0.00041, 4×6 0.00044로 렌더 노이즈 수준이다([비교 4×4](Previews/cottage_4x4m_game_v001_vs_kit.png), [비교 4×6](Previews/cottage_4x6m_game_v001_vs_kit.png): 왼쪽 원본, 오른쪽 게임용).

## 미리보기

- [크기 라인업](Previews/world_set_lineup_v001.png): 오른쪽부터 플레이어, 늑대, 바위, 풀, 나무, 오두막 4×4, 4×6. 게임 카메라 각도.
- [게임 화면 목업](../../../docs/images/world_pass_mockup_zoom100.png): 같은 리소스를 게임 카메라·실제 크기로 배치한 모습.

## 다시 만들기

```
blender -b --factory-startup --python tools/blender/make_world_set.py -- Resources/Game/WorldSet_v001/Specifications/world_set_config_v001.json
blender -b --factory-startup --python tools/blender/check_world_set.py -- Resources/Game/WorldSet_v001/world_set_manifest_v001.json Resources/Game/WorldSet_v001/Specifications/world_set_config_v001.json Resources/Game/WorldSet_v001/Previews
```

게임 대응 정보(대체 대상·크기 범위·색조·클립 대응)는 [설정 파일](Specifications/world_set_config_v001.json)에 쓰고, 수치(삼각형·크기·재질·클립 길이)는 스크립트가 GLB에서 잰다.

## 아직 없는 것(다음 모델링)

- 풀밭 지면 재질, 물가·다리, 나무 변형(작은 나무·침엽수), 바위 변형
- 야영지 천막, 모닥불, 약초 표식, 세라프 잔해, 드롭 아이템(금화·물약·갑옷), 축제 등불
- 그림자·큰 그림자용 오염 늑대 변형, 사슴과 동물
- 주민 NPC 3D 외형(12종 조합)과 줍기·물약 클립

이것들은 CODE-002 동안 기존 스프라이트를 빌보드로 계속 쓴다.
