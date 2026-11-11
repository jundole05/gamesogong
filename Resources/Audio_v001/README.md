# 소리 세트 v001 — 음악과 효과음

**상태: 리소스 준비 완료, 게임 연결 전.** 연결 작업은 [CODE-024](../../docs/coding-requests/CODE-024_audio.md)다.

- 모두 온라인에서 무료로 제공하는 전문 음원이다. **코드로 만든 소리는 하나도 없다.**
- 받은 파일을 다시 인코딩하지 않고 그대로 복사했다. 소리 크기는 측정해서 [매니페스트](audio_manifest_v001.json)에 파일마다 `gain_db`로 적었다.
- 정리 스크립트: [`tools/audio/make_audio_set.py`](../../tools/audio/make_audio_set.py)

## 출처와 라이선스

| 묶음 | 만든 사람 | 받은 곳 | 라이선스 | 게임 안 표기 |
|---|---|---|---|---|
| 음악 10곡 | Kevin MacLeod | [incompetech.com](https://incompetech.com/) | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) | **필수**(아래 문구) |
| RPG Audio | Kenney | [kenney.nl/assets/rpg-audio](https://kenney.nl/assets/rpg-audio) | CC0 1.0 | 필요 없음 |
| Impact Sounds | Kenney | [kenney.nl/assets/impact-sounds](https://kenney.nl/assets/impact-sounds) | CC0 1.0 | 필요 없음 |
| Interface Sounds | Kenney | [kenney.nl/assets/interface-sounds](https://kenney.nl/assets/interface-sounds) | CC0 1.0 | 필요 없음 |

Kenney 라이선스 원문은 `Licenses/`에 있다.

**게임 안 표기 문구(음악):**

```
음악: Kevin MacLeod (incompetech.com)
Licensed under Creative Commons: By Attribution 4.0
https://creativecommons.org/licenses/by/4.0/
```

## 음악

| 키 | 곡 | 쓰는 곳 | 길이 |
|---|---|---|---|
| `title` | Teller of the Tales | 시작 화면 | 3:32 |
| `village_riverford` | Thatched Villagers | 여울목 | 4:05 |
| `village_pinewatch` | Achaidh Cheide | 솔바람 초소 | 2:14 |
| `village_amberfield` | Folk Round | 황금들녘 | 3:03 |
| `village_mistharbor` | Midnight Tale | 안개나루 | 2:41 |
| `village_emberhollow` | Master of the Feast | 잿불골 | 3:48 |
| `field_day` | Celtic Impulse | 필드(길과 들판) | 2:38 |
| `field_quiet` | Moorland | 필드(마을과 길에서 먼 곳) | 5:39 |
| `combat` | Five Armies | 전투 | 2:35 |
| `danger` | Dark Walk | 약탈자·그림자 근처, 체력이 낮을 때 | 1:25 |

- 곡들은 처음과 끝이 있는 완성곡이다. 끝에서 앞으로 바로 이으면 어색하므로, 게임에서는 `sound_end_s` 몇 초 전부터 다음 재생과 겹쳐 서서히 바꾼다(CODE-024).
- `gain_db`는 모든 곡이 RMS -20 dBFS 근처로 같은 크기로 들리게 하는 값이다. 피크가 -1 dBFS를 넘지 않게 제한했다.

## 효과음

이벤트마다 2~10개의 변형이 있다. 게임은 매번 그중 하나를 고르고(직전과 다른 것), 전투와 발소리는 높낮이를 ±6% 흔들어 반복감을 줄인다.

| 이벤트 | 쓰는 곳 | 원본 |
|---|---|---|
| `sword_swing` | 검 휘두르기 | RPG Audio knifeSlice |
| `sword_draw` | 전투 시작 시 검 뽑기 | RPG Audio drawKnife |
| `hit_flesh` | 늑대·슬라임·그림자를 벰 | Impact impactPunch_medium |
| `hit_armour` | 약탈자를 벰 | Impact impactPlate_medium |
| `player_hurt` | 플레이어가 맞음 | Impact impactPunch_heavy |
| `enemy_defeat` | 적 쓰러짐 | Impact impactSoft_heavy |
| `dodge` | 회피 | RPG Audio cloth |
| `step_grass` / `step_dirt` / `step_stone` / `step_wood` | 발소리(땅 종류별) | Impact footstep_*, RPG Audio footstep |
| `pickup_coin` / `pickup_item` / `pickup_weapon` | 줍기 | RPG Audio handleCoins·handleSmallLeather, Impact impactMetal_light |
| `potion_use` | 물약 | Impact impactGlass_light |
| `equip` / `item_drop` | 장착·버리기 | RPG Audio beltHandle·clothBelt·dropLeather |
| `door` | 건물 문 | RPG Audio doorOpen |
| `ui_open` / `ui_close` / `ui_click` / `ui_hover` / `ui_error` | 창과 버튼 | Interface Sounds |
| `dialogue_open` / `dialogue_next` | 대화 | RPG Audio bookOpen, Interface select |
| `quest_accept` / `quest_complete` / `level_up` / `notify` | 진행 알림 | RPG Audio bookFlip, Interface confirmation·question |

## 다시 만들기

1. 위 표의 곡을 incompetech에서 받아 `<받은 폴더>/music/<곡 제목>.mp3`로 둔다.
2. Kenney 묶음 3개를 받아 `<받은 폴더>/x/kenney_<묶음 이름>/`에 푼다.
3. 실행: `python tools/audio/make_audio_set.py <받은 폴더>` (Python, numpy, soundfile 필요)
