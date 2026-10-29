# 그림자 적 v001 — 그림자(ShadowBeast)와 큰 그림자(ShadowBrute)

**상태: 제작 완료, 사용자 QC 대기.**

- 적 종류 1(그림자)과 2(큰 그림자)가 지금 쓰는 늑대 모델(색만 어둡게)을 대신한다([CODE-017](../../../docs/coding-requests/CODE-017_enemy_models.md)).
- 두 모델 모두 [전투 늑대](../Canine/WolfCombat_v001/README.md)의 **뼈 33개와 동작 6개**(대기, 걷기, 달리기, 물기, 피격, 사망)를 그대로 쓴다.
- 그래서 게임의 늑대 타이밍(물기 닿는 시점, 사망 유지)이 그대로 맞는다.
- 몸은 늑대 메시를 바탕으로 새로 꾸몄다([`make_shadow_beasts.py`](../../../tools/blender/make_shadow_beasts.py)).

| | 그림자(`enemy_shadow`) | 큰 그림자(`enemy_brute`) |
|---|---|---|
| 몸 | 늑대 모양 그대로 | 가슴, 목, 어깨를 부풀림 |
| 털 | 검보라 연기색. 늑대 털 결의 밝은 곳이 연보라로 남고, 결을 따라 흐르는 연기 줄무늬 | 숯처럼 검은 가죽에 용암 같은 붉은 균열 |
| 장식 | 목·등·꼬리를 따라 뒤로 휘며 솟는 연기 갈기(꼬리 쪽일수록 길다) | 구부러진 뿔 두 개, 등뼈를 따라 솟은 가시 |
| 눈 | 빛나는 청록 | 붉은색 |
| 삼각형 / primitive | 10,224 / 3 | 6,614 / 3 |
| GLB | [ShadowBeast_v001/Exports/enemy_shadow_v001.glb](ShadowBeast_v001/Exports/enemy_shadow_v001.glb) | [ShadowBrute_v001/Exports/enemy_brute_v001.glb](ShadowBrute_v001/Exports/enemy_brute_v001.glb) |
| 게임 배율 | 1.0 | 1.22(게임이 지금도 큰 그림자를 1.22배로 그린다) |

- 미리보기:
  - 그림자: [여러 방향](ShadowBeast_v001/Previews/enemy_shadow_v001_views.png), [동작 6종](ShadowBeast_v001/Previews/enemy_shadow_v001_motion.png)
  - 큰 그림자: [여러 방향](ShadowBrute_v001/Previews/enemy_brute_v001_views.png), [동작 6종](ShadowBrute_v001/Previews/enemy_brute_v001_motion.png)
- 갈기, 가시, 뿔은 가까운 몸 뼈 두 개를 따라 움직인다. 눈은 머리 뼈에 붙어 있다.

## 다시 만들기

```
blender -b Resources/Creatures/Canine/WolfCombat_v001/Parts/canine_wolf_combat_v001.blend --python tools/blender/make_shadow_beasts.py -- Resources/Creatures/Shadow/ShadowBeast_v001 shadow
blender -b Resources/Creatures/Canine/WolfCombat_v001/Parts/canine_wolf_combat_v001.blend --python tools/blender/make_shadow_beasts.py -- Resources/Creatures/Shadow/ShadowBrute_v001 brute
```

## 남은 QC

- **연기는 모양과 색으로만 표현했다:** 셰이더가 불투명이라 반투명·발광이 없다. 연기 갈기는 굳은 가시처럼 보일 수 있고, 일렁이는 움직임은 몸 동작을 따라갈 뿐이다.
- **큰 그림자의 부풀림:** 게임 배율 1.22배와 합쳐야 크게 보인다. 모델 자체 크기는 늑대와 거의 같다.
- **동작:** 늑대 동작을 그대로 써서, 걸음새는 늑대와 같다.
