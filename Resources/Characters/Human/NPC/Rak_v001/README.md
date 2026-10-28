# NPC 라크 v001 — 약탈자

**상태: 제작 완료, 사용자 QC 대기.**

- 몸: 플레이어와 같은 남성 성인 몸(LODW v010).
- 재사용(얼굴 새 설계 없음):
  - **얼굴:** 레온의 머리 형태와 얼굴 칠. 눈썹을 짙게, 눈을 갈색으로, 수염 자국을 진하게 바꿨다(가리개 위로 보이는 눈매가 날카롭게).
  - **상의:** 작업 상의를 어두운 회갈색으로 바꿨다(`doran.recolour_shirt`).
  - **망토:** 사하의 긴 망토(`saha.build_cloak`)를 어두운 자주색으로, 걸쇠는 강철로 바꿨다.
  - **허리띠:** 레온의 가죽 허리띠와 강철 버클.
- 새로 만든 것: 얼굴 가리개, 단검.

## 외형

2D 외형 색: 옷 0x624950, 머리 0x302b31, 장식 0xa87965.

| 부위 | 내용 |
|---|---|
| 얼굴 가리개 | 눈 바로 아래부터 턱 밑까지 코·입·턱을 덮는 자주색 천. 코에서 곧게 늘어져 입술 모양이 드러나지 않고, 옆은 귀 앞까지 온다 |
| 망토 | 어두운 자주색. 어깨를 덮고 뒤로 종아리까지 내려온다. 앞은 열려 있고 목 아래 강철 걸쇠 |
| 상의 | 소매 걷은 작업 상의, 어두운 회갈색 |
| 단검 | 오른쪽 허리띠에 칼집째 매달려 손잡이가 위로, 끝이 조금 앞으로 기운다. 가죽 칼집과 손잡이, 강철 날밑·칼집 끝·폼멜 |
| 머리카락 | 짧은 검은 머리(`hair_gen.make_short`) |

- 미리보기:
  - [4방향](Previews/rak_v001_views.png)
  - [얼굴](Previews/rak_v001_face.png)
  - [게임 카메라](Previews/rak_v001_game.png)
  - [동작 6종](Previews/rak_v001_motion.png)

## 결과

| 항목 | 값 |
|---|---:|
| 게임 GLB | [Exports/hum_npc_rak_v001.glb](Exports/hum_npc_rak_v001.glb) |
| 삼각형 | 31,016 |
| primitive | 10: 피부, 눈, 머리카락, 상의, 자주색 천(망토·가리개), 가죽, 강철, 하의, 신발 L/R |
| 뼈 / 클립 | 49 / 8(플레이어와 같은 이름과 같은 몸) |
| 키 | 1.74m |

| 파츠 | 삼각형 |
|---|---:|
| 머리(눈 재질 포함) | 5,344 |
| 짧은 머리 | 981 |
| 얼굴 가리개 | 1,096 |
| 작업 상의 | 5,999 |
| 망토와 걸쇠 | 2,084 |
| 허리띠, 단검 | 560 |
| 손, 신발 | 5,456 |
| 하의 | 4,043 |
| 피부(목·몸통, 팔, 다리) | 5,453 |

정확한 값은 [Specifications/rak_parts_v001.json](Specifications/rak_parts_v001.json)에 있다.

## 다시 만들기

```
blender -b --factory-startup --python tools/blender/make_npc_rak.py -- Resources/Characters/Human/NPC/Rak_v001
blender -b Resources/Characters/Human/NPC/Rak_v001/Parts/hum_npc_rak_v001.blend --python tools/blender/render_npc_preview.py -- Resources/Characters/Human/NPC/Rak_v001/Previews rak_v001
```

## 남은 QC

- **단검 공격 동작이 없다:** 단검은 칼집에 꽂힌 장식이다. 공격은 다른 주민처럼 검 공격 동작을 빈손으로 쓴다. 사하·단우의 활 공격과 함께 나중에 만든다.
- **망토:** 사하와 같은 모양이라, 달리기에서 옆자락이 무릎 앞까지 따라온다.
- **가리개:** 머리 뼈만 따른다. 고개를 크게 숙이면 아래 끝이 상의 깃에 닿을 수 있다.
