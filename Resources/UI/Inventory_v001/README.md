# 인벤토리 UI v001 — 새 디자인

**상태: 시안과 그림 리소스 완성, 게임 연결 전(사용자 QC 대기).**

- 지금 인벤토리는 색 사각형과 선으로 아이콘을 직접 그린다.
- 새 디자인은 [아이템 아이콘](../Items_v001/README.md)과 그림 리소스로 화면을 꾸민다.
- 게임 화면(1280×720) 기준이다.
- 만든 스크립트: [`tools/ui/make_inventory_ui.py`](../../../tools/ui/make_inventory_ui.py)(Python과 Pillow)
- 게임 연결: [CODE-022](../../../docs/coding-requests/CODE-022_items_inventory.md)

![시안](inventory_mockup_v001.png)

## 화면 구성

| 영역 | 내용 |
|---|---|
| 큰 패널 | 짙은 남색 가죽 바탕, 청동 이중 테두리, 네 모서리 징. 게임 화면은 어둡게 깔린다 |
| 제목 띠 | 위쪽 가운데 "인벤토리" |
| 닫기 | 오른쪽 위 둥근 × 단추 |
| 캐릭터 장비(왼쪽) | 가운데 캐릭터 액자(3D 캐릭터를 그릴 자리), 왼쪽 무기 칸과 오른쪽 갑옷 칸(84px, 등급 테두리), 레벨 표시 |
| 능력치 상자 | 아이콘과 함께 두 줄씩: 공격력, 방어력, 최대 체력, 민첩, 힘, 공격 간격 |
| 모험가의 가방(오른쪽) | 금화 아이콘과 수, 물약 아이콘과 개수, 칸 사용 수. 아래 6×4 칸(80px, 8px 간격) |
| 가방 칸 | 등급별 테두리(희귀부터 모서리 금장식, 고급부터 안쪽 빛), 아이콘, 왼쪽 아래 등급 점 |
| 툴팁 | 큰 아이콘, 등급 색 이름, 종류와 계열, 능력치(아이콘), 장착 시 변화(▲ 초록 / ▼ 빨강 / ＝), 조작 안내 |
| 아래 안내 | 조작 방법과 등급 색 범례 |

## 파일

| 경로 | 내용 | 쓰는 법 |
|---|---|---|
| `Frames/panel_frame.png` | 큰 패널 256px | 9분할, 모서리 40px |
| `Frames/tooltip_frame.png` | 툴팁·작은 상자 128px | 9분할, 모서리 20px |
| `Frames/header_ribbon.png` | 제목 띠 360×56 | 그대로 |
| `Frames/slot_t0.png`~`slot_t5.png` | 칸 96px: 빈 칸, 일반, 고급, 희귀, 영웅, 전설 | 칸 크기로 늘림 |
| `Frames/slot_hover.png` | 마우스 올림·놓을 수 있는 칸 표시 | 칸 위에 덮음 |
| `Frames/slot_weapon_empty.png`, `slot_armor_empty.png` | 빈 장비 칸(흐린 검·갑옷 그림자) | 장착 칸이 비었을 때 |
| `Icons/stat_*.png` | 능력치 아이콘 48px: attack, defense, health, agility, strength, interval | 능력치 상자, 툴팁 |
| `Atlas/items_atlas_v001.png` + `.json` | 아이템 아이콘 58개를 128px 칸으로 모은 그림과 칸 좌표 | 아이콘 그리기 |
| `inventory_layout_v001.json` | 모든 요소의 화면 좌표(1280×720) | 배치 |
| `inventory_mockup_v001.png` | 완성 시안 | 참고 |

## 다시 만들기

```
python tools/ui/make_inventory_ui.py
```

(아이템 아이콘을 먼저 만든 뒤 실행한다.)
