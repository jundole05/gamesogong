# NPC 라크 v002 — 단검 공격 동작과 손 무기

**상태: 제작 완료, 사용자 QC 대기.**

- 바탕: [v001](../Rak_v001/README.md)과 외형이 같다. 외형, 얼굴, 옷 설명은 v001 문서에 있다.
- 바뀐 점:
  - **새 클립 `hum_attack_dagger`**(16프레임, 30fps): 오른손을 허리 뒤로 당겼다가 몸을 숙이며 앞으로 찌른다. 기존 클립 8개는 그대로라, 클립은 모두 9개다.
  - **손 무기 `hand_dagger`:** 오른손에 쥔 단검(강철색, 날 20cm). 오른 손뼈에만 붙어 있다.
  - **평소 무기 `dagger_hilt`:** 칼집에 꽂힌 단검 손잡이(날밑·손잡이·폼멜)를 따로 떼어 냈다. 게임이 공격하는 동안 숨길 수 있다.
  - 두 무기 메시는 재질이 하나씩이라, primitive가 10개에서 12개가 됐다.
- **게임 표시 규칙:** 손 무기는 공격 클립이 재생되는 동안에만 보이고, 그동안 평소 무기는 숨긴다. 나머지 시간은 반대다([CODE-015](../../../../docs/coding-requests/CODE-015_weapon_attacks.md)).

## 동작

[공격 미리보기](Previews/rak_v002_attack.png)

- **행:** 게임 시점, 정면, 옆면.
- **열:**
  - 첫 열: 대기(평소 무기 보임).
  - 나머지 열: 공격 클립의 시작, 25%, 50%, 60%, 72%, 85% 지점(손 무기 보임).

1. 프레임 1~5: 몸통을 오른쪽으로 22° 돌리며, 단검 든 오른손을 허리 뒤로 당긴다.
2. 프레임 5~8: 몸을 12° 숙이고 반대로 돌리며, 오른팔을 앞으로 곧게 찌른다.
3. 프레임 8~10: 찌른 채 멈춘다.
4. 프레임 10~16: 대기 자세로 돌아온다.

- **만든 방법:** [`npc_weapon_clips.py`](../../../../tools/blender/npc_weapon_clips.py)
  - 대기 첫 프레임에서 출발한다.
  - 핵심 자세마다 몸통을 돌리고 팔뼈를 목표 방향으로 겨눈다. 그 사이 프레임은 부드럽게 잇는다.
  - 다리와 골반은 대기 자세 그대로라 발이 움직이지 않는다.
- **손 무기 위치:** [`make_npc_weapons.py`](../../../../tools/blender/make_npc_weapons.py)
  - 찌른 순간의 손 위치에서 만든 뒤, 손뼈의 기본 자세로 되돌려 붙였다.

## 결과

| 항목 | 값 |
|---|---:|
| 게임 GLB | [Exports/hum_npc_rak_v002.glb](Exports/hum_npc_rak_v002.glb) |
| 삼각형 | 31,296 |
| primitive | 12 |
| 뼈 / 클립 | 49 / 9 |

정확한 값은 [Specifications/rak_parts_v002.json](Specifications/rak_parts_v002.json)에 있다.

## 다시 만들기

```
blender -b Resources/Characters/Human/NPC/Rak_v001/Parts/hum_npc_rak_v001.blend --python tools/blender/make_npc_weapons.py -- Resources/Characters/Human/NPC/Rak_v002 rak
```

## 남은 QC

- **손가락:** 쥐는 손은 손가락을 같은 각도로 한꺼번에 굽힌 것이다. 가까이서 보면 무기를 감싸 쥐지 않고 주먹 앞에 무기가 붙어 있다.
- **화살과 효과:** 칼집은 그대로 보인다. 공격하는 동안에는 손잡이만 사라져, 칼집에서 뽑은 것처럼 보인다.
