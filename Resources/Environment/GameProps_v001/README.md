# 게임 소품 v001 — 풀밭 지면·다리·야영지·전리품

**상태: 제작 완료, 사용자 QC 대기.** 3D 월드 패스로 게임 화면에 바로 필요한 리소스를 처음부터 게임용으로 만들었다. 게임 연결 정보는 [월드 세트 v002 매니페스트](../../Game/WorldSet_v002/world_set_manifest_v002.json)에 있다.

## 리소스

| 파일 | 대체하는 게임 요소 | 삼각형 | 크기(가로×앞뒤×높이 m) | 재질 |
|---|---|---:|---|---|
| `ground_grass_tile_2m_v001` | 풀밭 지면 재질 | 2 | 2×2 | 풀밭 |
| `bridge_deck_1m_v001` | 다리 타일 상판 | 72 | 1.0×1.0×0.19 | 나무판 |
| `bridge_rail_1m_v001` | 물 쪽 다리 난간 | 36 | 0.1×1.0×1.4 (물속 0.5 포함) | 나무판 |
| `camp_tent_v001` | 야영지 천막 | 295 | 2.1×4.0×1.57 (줄·말뚝 포함) | 캔버스·나무판·밧줄 |
| `campfire_v001` | 모닥불(불꽃은 기존 셰이더) | 754 | 1.1×1.1×0.46 | 돌·재·나무판 |
| `loot_coin_pile_v001` | 금화 전리품 | 360 | 0.31×0.29×0.06 | 금 |
| `loot_potion_v001` | 물약 전리품 | 188 | 0.16×0.15×0.24 | 붉은 유리·코르크 |
| `loot_armour_leather_v001` | 갑옷 전리품(세운 가죽 흉갑) | 396 | 0.36×0.24×0.49 | 가죽·철 |

무기 전리품은 새로 만들지 않고 플레이어가 드는 검(`SwordBasic_v001/Exports/prop_sword_common_v001.glb`)을 바닥에 눕혀 쓴다.

- 축·원점: Blender Z-up·정면 +Y(GLB Y-up·정면 -Z), 원점은 지면. 다리·천막·모닥불·전리품은 바닥 중심, 지면 타일은 모서리(흙 타일과 같은 배치).
- 다리: 앞뒤 축이 통행 방향이다. 상판 윗면 +0.06m, 받침보는 지면 아래 0.13m까지 내려간다. 난간은 x=0에 있어 코드가 다리 가장자리로 0.45m 옮기고, 기둥이 한쪽 끝에 있어 이어 붙이면 1m마다 기둥이 선다.
- 모닥불 불꽃 기준점: GLB 좌표 (0, 0.22, 0).
- 전리품은 실제 크기로는 화면에서 15~30px이라, 매니페스트의 `display_scale`(1.2~1.4)을 곱해 그린다.

## 재질 라이브러리

[tools/blender/game_materials.py](../../../tools/blender/game_materials.py)가 numpy로 주기적 노이즈를 만들어 **이음매 없이 반복되는** 텍스처를 생성한다. 각 재질은 반복 한 번이 덮는 실제 크기가 정해져 있고, 소품 UV는 면 방향 기준 월드 투영으로 펼친다. 그래서 다른 소품끼리도 텍셀 밀도가 같다. 나무 결은 판자·기둥 길이 방향을 따른다.

| 재질 | 반복 크기 | 해상도 | 용도 |
|---|---:|---:|---|
| 풀밭 | 2m | 1024² | 지면 |
| 나무판 | 1m | 512² | 다리·천막 기둥·말뚝·장작 |
| 캔버스 | 1m | 512² | 천막 |
| 돌 | 0.5m | 512² | 모닥불 돌 고리 |
| 가죽 | 0.5m | 512² | 갑옷 |
| 재 | 0.8m | 512² | 모닥불 바닥 |

금·철·붉은 유리·코르크·밧줄은 상수 PBR 재질이다. 텍스처는 기본색(sRGB), 노멀(선형, OpenGL +Y), MR(G 거칠기, B 금속도)이고 GLB에 들어 있다. 원본 PNG는 `Textures/`에 있다.

## 미리보기

- [소품 확대](Previews/game_props_closeups_v001.png): 게임 각도. 위 줄 다리 상판·난간·천막·모닥불, 아래 줄 풀밭 타일·갑옷·금화·물약.
- [게임 화면 목업 v2](../../../docs/images/world_pass_mockup_v2_zoom100.png), [줌 1.5](../../../docs/images/world_pass_mockup_v2_zoom150.png): 풀밭과 흙길, 물을 건너는 다리, 오두막 옆 야영지, 늑대 근처 전리품을 게임 카메라·실제 크기로 배치했다. 물은 단순 재질이며 게임에서는 기존 물결 셰이더를 쓴다.

Blender 5.2.2 LTS / Cycles CPU로 실제 메시를 렌더했다. 게임 화면이나 성능 측정은 아니다.

## 파일과 다시 만들기

- 원본: [Parts/game_props_v001.blend](Parts/game_props_v001.blend), GLB: `Exports/`, 수치: [Specifications/game_props_stats_v001.json](Specifications/game_props_stats_v001.json)

```
blender -b --factory-startup --python tools/blender/make_game_props.py -- Resources/Environment/GameProps_v001
blender -b --factory-startup --python tools/blender/render_props_preview.py -- Resources/Environment/GameProps_v001 docs/images
```

## 남은 QC

- 판자·캔버스·돌 텍스처는 절차 생성이라 손으로 그린 질감보다 단순하다. 게임 크기에서는 충분하지만 확대 검수 대상이다.
- 천막은 단면 캔버스(양면 렌더링)다. 입구 덮개가 열린 자세로 고정되어 있다.
- 물가 경사·수면 메시, 약초 표식, 세라프 잔해, 축제 등불은 아직 없다.
