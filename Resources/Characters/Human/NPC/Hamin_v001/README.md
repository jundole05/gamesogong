# NPC 하민 v001 — 이동 상인

**상태: 제작 완료, 사용자 QC 대기.**

- 몸: 플레이어와 같은 남성 성인 몸(LODW v010).
- 만드는 스크립트: [`make_npc_traveller.py`](../../../../tools/blender/make_npc_traveller.py) `hamin`.
  - 야영지 관리인([Keeper v001](../Keeper_v001/README.md))과 외투·배낭을 같이 쓴다.
- 얼굴: 새로 설계하지 않았다.
  - 도란의 머리 형태와 얼굴 칠을 쓴다.
  - 눈썹은 머리색에 맞추고, 혈색과 주름은 조금 옅게 했다.

## 외형

2D 외형 색: 옷 0x87624b, 머리 0x3a3030, 장식 0xd5ae67.

| 부위 | 내용 |
|---|---|
| 여행 외투 | 무릎까지 오는 갈색 외투. 몸에 맞는 소매, 조금 벌어지는 자락, 가죽 소맷단·밑단·앞 장식선, 같은 천의 깃, 가죽 허리띠와 놋쇠 버클 |
| 배낭 | 등에 멘 천 배낭. 덮개와 놋쇠 버클이 있다. 위에 말아 묶은 침낭을 가죽끈 두 줄로 묶었다 |
| 멜빵 | 배낭 위에서 양 어깨를 넘어 가슴 앞으로 내려오는 가죽끈 |
| 머리카락 | 짧은 검은 갈색 머리(`hair_gen.make_short`) |

- 미리보기:
  - [4방향](Previews/hamin_v001_views.png)
  - [얼굴](Previews/hamin_v001_face.png)
  - [게임 카메라](Previews/hamin_v001_game.png)
  - [동작 6종](Previews/hamin_v001_motion.png)

## 결과

| 항목 | 값 |
|---|---:|
| 게임 GLB | [Exports/hum_npc_hamin_v001.glb](Exports/hum_npc_hamin_v001.glb) |
| 삼각형 | 26,212 |
| primitive | 10: 피부, 눈, 머리카락, 외투, 배낭 천, 가죽, 놋쇠, 하의, 신발 L/R |
| 뼈 / 클립 | 49 / 8(플레이어와 같은 이름과 같은 몸) |
| 키 | 1.74m |

| 파츠 | 삼각형 |
|---|---:|
| 머리(눈 재질 포함) | 5,344 |
| 짧은 머리 | 976 |
| 외투 상체·소매, 자락, 깃, 허리띠 | 4,192 |
| 배낭과 침낭 | 480 |
| 멜빵 | 776 |
| 손, 신발 | 5,456 |
| 하의(외투 아래) | 2,568 |
| 피부(목, 손목, 다리) | 6,420 |

정확한 값은 [Specifications/hamin_parts_v001.json](Specifications/hamin_parts_v001.json)에 있다.

## 다시 만들기

```
blender -b --factory-startup --python tools/blender/make_npc_traveller.py -- Resources/Characters/Human/NPC/Hamin_v001 hamin
blender -b Resources/Characters/Human/NPC/Hamin_v001/Parts/hum_npc_hamin_v001.blend --python tools/blender/render_npc_preview.py -- Resources/Characters/Human/NPC/Hamin_v001/Previews hamin_v001
```

## 남은 QC

- **얼굴:** 도란과 같은 얼굴이다. 수염과 모자가 없고, 머리색과 옷으로 구별한다.
- **배낭:** 가슴·척추 뼈에 붙어 있다. 몸을 크게 숙이는 사망 동작에서 배낭이 외투에 살짝 묻힐 수 있다.
