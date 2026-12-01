# 대화·퀘스트 UI v001

대화창, 선택지, 퀘스트 추적창, 세계 수첩, NPC 머리 위 표시에 쓰는 그림이다.
인벤토리·시작 화면과 같은 풍(남색 가죽, 청동 테두리, 금 징, 청록 포인트)으로 그렸다.

- 만든 스크립트: [`tools/ui/make_dialogue_ui.py`](../../../tools/ui/make_dialogue_ui.py) (색과 가죽 무늬는 `make_title_ui.py`에서 가져온다)
- 게임 코드: `SimpleGame/FirstLevelDialogue.cpp`

| 파일 | 크기 | 쓰는 법 |
|---|---|---|
| `dialogue_frame_v001.png` | 192 | 대화창 9분할, 모서리 36 |
| `name_plate_v001.png` | 256×44 | 말하는 사람 이름 띠, 9분할 모서리 22 |
| `emblem_frame_v001.png` | 88 | 직업 문장 메달 |
| `Jobs/job_*_v001.png` | 56 | 직업 문장 8종(촌장, 조사관, 사냥꾼, 치료사, 상인, 아이, 목수, 약탈자) |
| `choice_{normal,hover,pressed,disabled}_v001.png` | 160×44 | 선택지 단추, 9분할 모서리 16. 왼쪽 홈에 번호 배지 |
| `key_badge_v001.png` | 28 | 선택지 번호(1~4) 배지 |
| `tracker_frame_v001.png` | 128 | 퀘스트 추적창·위쪽 상태 띠, 반투명 9분할 모서리 20 |
| `Icons/quest_{active,turnin,done,failed,growth}_v001.png` | 24 | 진행 중(금), 보고할 일(청록), 완료, 실패, 성장 |
| `marker_new_v001.png` / `marker_turnin_v001.png` | 36×52 | NPC 머리 위 금색 `!`(새 일) / 청록 `?`(보고할 일) |
| `divider_v001.png` | 512×12 | 구분선 |
| `gauge_frame_v001.png` / `gauge_fill_v001.png` | 128×14 | 마을 지표 막대(틀 9분할 모서리 6, 채움은 색을 곱해 늘림) |

세계 수첩 패널과 제목 띠는 인벤토리의 `panel_frame.png`, `header_ribbon.png`를 그대로 쓴다.

## 다시 만들기

```
python tools/ui/make_dialogue_ui.py
```
