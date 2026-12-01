# HUD v001 — 상태창, 체력·경험치 막대, 단축칸, 지도

인벤토리·시작 화면·대화 UI와 같은 풍(남색 가죽, 청동 테두리, 금 징, 청록 포인트)으로 그렸다.

- 만든 스크립트: [`tools/ui/make_hud_ui.py`](../../../tools/ui/make_hud_ui.py)
- 게임 코드: `SimpleGame/FirstLevelHud.cpp`(상태창, 지도), `SimpleGame/FirstLevelUI.cpp`(단축칸)

| 파일 | 크기 | 쓰는 법 |
|---|---|---|
| `status_frame_v001.png` | 192×96 | 왼쪽 아래 상태창 판, 9분할 모서리 24 |
| `portrait_ring_v001.png` | 100 | 초상화 둘레 청동 고리(가운데 반지름 약 38 투명) |
| `level_badge_v001.png` | 40 | 레벨 배지 |
| `bar_trough_v001.png` | 128×24 | 막대 빈 홈, 9분할 모서리 8 |
| `bar_health_v001.png`, `bar_health_low_v001.png`, `bar_exp_v001.png` | 128×20 | 막대 채움(가로로 늘림) |
| `actionbar_frame_v001.png` | 192×96 | 아래 단축칸 판, 9분할 모서리 26 |
| `slot_{normal,hover,pressed,active}_v001.png` | 64 | 단축칸, 9분할 모서리 12. active는 지금 열린 화면(능력치·가방·휴식) |
| `key_tag_v001.png` | 32×18 | 단축키 표시, 9분할 모서리 6 |
| `minimap_frame_v001.png` | 224 | 지도 틀(제목 띠와 안쪽 홈), 9분할 모서리 40 |
| `Map/map_{village,camp,player,quest,turnin}_v001.png` | 16 | 지도 아이콘. player는 오른쪽(+x)을 가리키고 게임이 바라보는 방향으로 돌린다 |

## 다시 만들기

```
python tools/ui/make_hud_ui.py
```
