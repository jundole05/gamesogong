# NPC 단우 v001 — 사냥꾼

**상태: 제작 완료, 사용자 QC 대기.**

- 몸: 플레이어와 같은 남성 성인 몸(LODW v010).
- 재사용(얼굴 새 설계 없음):
  - **얼굴:** 레온의 머리 형태(`male_face` 기본값)와 얼굴 칠 설정. 눈썹은 머리색에 맞춰 짙은 갈색, 눈은 갈색으로 바꿨다.
  - **머리 모양:** 레온의 짧은 머리 설정에 짙은 갈색만 바꿨다.
  - **상의:** 작업 상의를 녹색으로 바꿨다(오렌과 같은 방식, `doran.recolour_shirt`).
  - **활과 화살통:** 사하의 [`npc_archery`](../../../../tools/blender/npc_archery.py)를 남성 등에 맞춰 놓았다.
- 새로 만든 것: 가죽 조끼, 챙 넓은 펠트 모자.

## 외형

2D 외형 색: 옷 0x65704a, 머리 0x5b432c, 장식 0xb7a17b.

| 부위 | 내용 |
|---|---|
| 상의 | 소매 걷은 작업 상의, 녹색 |
| 조끼 | 갈색 가죽 조끼. 어깨부터 상의 밑단까지 몸통을 감싸고, 앞은 V자로 열려 아래로 갈수록 좁아진다 |
| 모자 | 갈색 펠트 모자. 둥근 꼭대기에 앞뒤로 살짝 눌린 자국이 있고, 넓은 챙은 앞뒤가 조금 처진다. 밝은 띠와 왼쪽에 꽂은 깃털 하나 |
| 머리카락 | 짧은 짙은 갈색 머리(`hair_gen.make_short`) |
| 활과 화살통 | 화살통은 오른쪽 어깨 뒤에, 활은 등 뒤에 엇갈려 멘다. 오른쪽 어깨에서 왼쪽 엉덩이로 가는 가죽 끈 |

- 미리보기:
  - [4방향](Previews/danwoo_v001_views.png)
  - [얼굴·모자](Previews/danwoo_v001_face.png)
  - [게임 카메라](Previews/danwoo_v001_game.png)
  - [동작 6종](Previews/danwoo_v001_motion.png)

## 결과

| 항목 | 값 |
|---|---:|
| 게임 GLB | [Exports/hum_npc_danwoo_v001.glb](Exports/hum_npc_danwoo_v001.glb) |
| 삼각형 | 31,490 |
| primitive | 10: 피부, 눈, 머리카락, 상의, 가죽(조끼·끈·활·화살통), 펠트(모자), 밝은 장식(깃털·화살깃·시위·모자띠), 하의, 신발 L/R |
| 뼈 / 클립 | 49 / 8(플레이어와 같은 이름과 같은 몸) |
| 키 | 1.76m(모자 포함) |

| 파츠 | 삼각형 |
|---|---:|
| 머리(눈 재질 포함) | 5,344 |
| 짧은 머리 | 981 |
| 작업 상의 | 5,999 |
| 조끼 | 1,920 |
| 모자 | 1,466 |
| 활, 화살통, 끈 | 828 |
| 손, 신발 | 5,456 |
| 하의 | 4,043 |
| 피부(목·몸통, 팔, 다리) | 5,453 |

정확한 값은 [Specifications/danwoo_parts_v001.json](Specifications/danwoo_parts_v001.json)에 있다.

## 다시 만들기

```
blender -b --factory-startup --python tools/blender/make_npc_danwoo.py -- Resources/Characters/Human/NPC/Danwoo_v001
blender -b Resources/Characters/Human/NPC/Danwoo_v001/Parts/hum_npc_danwoo_v001.blend --python tools/blender/render_npc_preview.py -- Resources/Characters/Human/NPC/Danwoo_v001/Previews danwoo_v001
```

## 남은 QC

- **활 공격 동작이 없다:** 사하와 같다. 활과 화살통은 등에 멘 장식이고, 공격은 검 공격 동작을 빈손으로 쓴다.
- **조끼:** 겨드랑이 쪽에서 상의 소매 윗부분(부푼 어깨)이 조끼 가장자리에 살짝 겹쳐 보인다.
- **얼굴:** 레온과 같은 얼굴이다. 모자와 눈 색, 옷으로 구별한다.
