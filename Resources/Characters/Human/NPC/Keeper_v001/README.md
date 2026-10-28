# NPC 야영지 관리인 v001

**상태: 제작 완료, 사용자 QC 대기.**

- 몸: 플레이어와 같은 남성 성인 몸(LODW v010).
- 만드는 스크립트: [`make_npc_traveller.py`](../../../../tools/blender/make_npc_traveller.py) `keeper`.
  - 이동 상인 하민([Hamin v001](../Hamin_v001/README.md))과 외투·배낭을 같이 쓴다.
- 얼굴: 새로 설계하지 않았다.
  - 레온의 머리 형태와 얼굴 칠을 쓴다.
  - 눈썹은 회색으로 바꾸고, 주름은 진하게(0.7), 수염 자국은 없앴다.
  - 오렌의 턱수염·콧수염을 회색으로 붙였다.

## 하민과 구별되는 점

| | 하민 | 관리인 |
|---|---|---|
| 외투 색 | 갈색 | 주황빛 황갈색(게임의 관리인 색 0xc88b56) |
| 머리 | 짧은 검은 갈색, 앞머리 갈래 | 짧은 회색, 뒤로 넘긴 결 |
| 얼굴 | 도란 얼굴, 수염 없음 | 레온 얼굴, 회색 턱수염과 콧수염 |

- 처음에는 어깨까지 오는 긴 머리로 만들었다.
  - 넓은 외투 깃에 걸려 뒤로 붕 뜨거나, 짧게 줄이면 귀 뒤에 덩어리처럼 붙었다.
  - 그래서 짧은 회색 머리와 턱수염으로 구별했다.

## 외형

| 부위 | 내용 |
|---|---|
| 여행 외투 | 무릎까지 오는 주황빛 황갈색 외투. 하민과 같은 모양(가죽 장식, 깃, 허리띠, 놋쇠 버클) |
| 배낭 | 하민과 같은 천 배낭, 덮개, 침낭 |
| 멜빵 | 하민과 같다 |
| 머리와 수염 | 짧은 회색 머리, 회색 턱수염과 콧수염 |

- 미리보기:
  - [4방향](Previews/keeper_v001_views.png)
  - [얼굴](Previews/keeper_v001_face.png)
  - [게임 카메라](Previews/keeper_v001_game.png)
  - [동작 6종](Previews/keeper_v001_motion.png)

## 결과

| 항목 | 값 |
|---|---:|
| 게임 GLB | [Exports/hum_npc_keeper_v001.glb](Exports/hum_npc_keeper_v001.glb) |
| 삼각형 | 27,170 |
| primitive | 10: 피부, 눈, 머리카락(턱수염·콧수염 포함), 외투, 배낭 천, 가죽, 놋쇠, 하의, 신발 L/R |
| 뼈 / 클립 | 49 / 8 |
| 키 | 1.74m |

정확한 값은 [Specifications/keeper_parts_v001.json](Specifications/keeper_parts_v001.json)에 있다.

## 다시 만들기

```
blender -b --factory-startup --python tools/blender/make_npc_traveller.py -- Resources/Characters/Human/NPC/Keeper_v001 keeper
blender -b Resources/Characters/Human/NPC/Keeper_v001/Parts/hum_npc_keeper_v001.blend --python tools/blender/render_npc_preview.py -- Resources/Characters/Human/NPC/Keeper_v001/Previews keeper_v001
```

## 남은 QC

- **관리인은 주민이 아니다:** 야영지에 서 있는 별도 인물(`FirstLevel::keeper`)이다. 게임에서는 대기 동작만 쓸 가능성이 크다(연결은 CODE-012).
- **얼굴:** 레온과 같은 얼굴이다. 회색 머리와 수염으로 구별한다.
