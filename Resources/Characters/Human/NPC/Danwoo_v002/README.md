# NPC 단우 v002 — 활 공격 동작과 손 무기

**상태: 제작 완료, 사용자 QC 대기.**

- 바탕: [v001](../Danwoo_v001/README.md)과 외형이 같다. 외형, 얼굴, 옷 설명은 v001 문서에 있다.
- 바뀐 점:
  - **새 클립 `hum_attack_bow`**(25프레임, 30fps): 왼손에 활을 들어 올리고, 오른손으로 시위를 턱까지 당겼다가 놓는다. 기존 클립 8개는 그대로라, 클립은 모두 9개다.
  - **손 무기 `hand_bow`:** 왼손에 세워 쥔 활(가죽색, 시위 포함). 왼 손뼈에만 붙어 있다.
  - **평소 무기 `back_bow`:** 등에 멘 활를 따로 떼어 냈다. 게임이 공격하는 동안 숨길 수 있다.
  - 두 무기 메시는 재질이 하나씩이라, primitive가 10개에서 12개가 됐다.
- **게임 표시 규칙:** 손 무기는 공격 클립이 재생되는 동안에만 보이고, 그동안 평소 무기는 숨긴다. 나머지 시간은 반대다([CODE-015](../../../../docs/coding-requests/CODE-015_weapon_attacks.md)).

## 동작

[공격 미리보기](Previews/danwoo_v002_attack.png)

- **행:** 게임 시점, 정면, 옆면.
- **열:**
  - 첫 열: 대기(평소 무기 보임).
  - 나머지 열: 공격 클립의 시작, 25%, 50%, 60%, 72%, 85% 지점(손 무기 보임).

1. 프레임 1~7: 활을 든 왼팔을 앞으로 올리고, 오른손은 시위로 가져간다.
2. 프레임 7~14: 몸통을 왼쪽 어깨가 앞으로 오게 35° 돌리며, 오른쪽 팔꿈치를 뒤로 빼 시위를 턱까지 당긴다.
3. 프레임 14~16: 당긴 채로 멈춘다.
4. 프레임 16~18: 놓는다. 오른손이 귀 뒤로 튕긴다.
5. 프레임 18~25: 대기 자세로 돌아온다.

- **만든 방법:** [`npc_weapon_clips.py`](../../../../tools/blender/npc_weapon_clips.py)
  - 대기 첫 프레임에서 출발한다.
  - 핵심 자세마다 몸통을 돌리고 팔뼈를 목표 방향으로 겨눈다. 그 사이 프레임은 부드럽게 잇는다.
  - 다리와 골반은 대기 자세 그대로라 발이 움직이지 않는다.
- **손 무기 위치:** [`make_npc_weapons.py`](../../../../tools/blender/make_npc_weapons.py)
  - 시위를 다 당긴 순간의 손 위치에서 만든 뒤, 손뼈의 기본 자세로 되돌려 붙였다.

## 결과

| 항목 | 값 |
|---|---:|
| 게임 GLB | [Exports/hum_npc_danwoo_v002.glb](Exports/hum_npc_danwoo_v002.glb) |
| 삼각형 | 31,910 |
| primitive | 12 |
| 뼈 / 클립 | 49 / 9 |

정확한 값은 [Specifications/danwoo_parts_v002.json](Specifications/danwoo_parts_v002.json)에 있다.

## 다시 만들기

```
blender -b Resources/Characters/Human/NPC/Danwoo_v001/Parts/hum_npc_danwoo_v001.blend --python tools/blender/make_npc_weapons.py -- Resources/Characters/Human/NPC/Danwoo_v002 danwoo
```

## 남은 QC

- **손가락:** 쥐는 손은 손가락을 같은 각도로 한꺼번에 굽힌 것이다. 가까이서 보면 무기를 감싸 쥐지 않고 주먹 앞에 무기가 붙어 있다.
- **화살과 효과:** 손 활의 시위는 당겨지지 않고 곧은 채다. 화살 메시는 없다. 날아가는 화살은 게임의 2D 활 효과가 맡는다.
