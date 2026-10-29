# 아이템 모델·아이콘 v001

**상태: 제작 완료, 사용자 QC 대기.**

- 게임 코드의 아이템 구조([`RpgProgress.h`](../../../SimpleGame/RpgProgress.h))를 그대로 따른다.
- 모든 아이템을 같은 정사영 카메라와 같은 세 조명(주광·보조광·윤곽광)으로 렌더했다.
- 아이콘은 투명 배경 PNG(256px)다.
- 무기·갑옷은 바닥에 떨어진 전리품용 GLB도 함께 만들었다.
- 만든 스크립트: [`make_item_icons.py`](../../../tools/blender/make_item_icons.py)
- 게임 연결: [CODE-022](../../../docs/coding-requests/CODE-022_items_inventory.md)

## 게임의 아이템 목록(코드에서 찾은 것)

| 종류 | 코드 | 내용 |
|---|---|---|
| 무기 | `ItemKind::Weapon` | 계열 3 × 등급 4 = 12종. 이름 "<등급> <계열>의 검" |
| 갑옷 | `ItemKind::Armor` | 계열 3 × 등급 4 = 12종. 이름 "<등급> <계열>의 갑옷" |
| 동전 | `ItemKind::Coin`, `RpgProgress::coins` | 금화 |
| 회복 물약 | `ItemKind::Potion`, `RpgProgress::potions` | 최대 체력 50% 회복 |
| 약초 | `world.herbs` | 약초 길 이벤트에서 모으는 약초 |
| 세라프 유물 | 유물 터(`relicSite`) | 이야기 유물 |

- **계열(`variant`):**
  - 0 수호자: 체력 보너스
  - 1 추적자: 민첩 보너스
  - 2 선봉: 힘 보너스
- **등급(`tier`):**
  - 1 일반(회색)
  - 2 고급(초록)
  - 3 희귀(파랑)
  - 4 영웅(보라)
- **능력치:**
  - 무기: 공격력 = 등급×4
  - 갑옷: 방어력 = 등급×2
  - 계열 보너스 = 등급

## 계열과 등급별 외형

| | 수호자(체력) | 추적자(민첩) | 선봉(힘) |
|---|---|---|---|
| 검 | 곧고 넓은 날, 아래로 휜 날밑과 둥근 끝, 큰 원판 폼멜(보석) | 가늘게 휜 곡검, 손을 감싸는 손잡이 고리, 감긴 손잡이 | 넓고 긴 양손검, 홈 파인 날, 넓은 가시 날밑, 긴 손잡이와 손잡이 고리 |
| 갑옷 | 판금 흉갑: 둥근 어깨받이 두 겹, 가운데 능선, 판 허리 장식, 버클 | 가죽 조끼: 두건 깃, 엇갈린 띠와 버클, 허리 주머니 | 사슬 셔츠: 가시 어깨판, 털 깃, 앞 휘장(등급 색 천) |

| 등급 | 변화 |
|---|---|
| 일반 | 무딘 쇠, 보석 없음 |
| 고급 | 밝은 강철, 초록 보석, 갑옷 바느질 선 |
| 희귀 | 푸른 강철, 금 날밑·장식, 파란 보석 |
| 영웅 | 보랏빛 강철, 금장식, 보라 보석, 날에 보라 상감(검)·금 날개 장식 |

- 보석 색은 게임의 등급 테두리 색(`BorderColor`)과 같다.
- 동전, 물약, 유물 아이콘은 게임이 이미 쓰는 GLB를 같은 조명으로 렌더했다. 약초는 새로 만든 약초 다발이다.

## 파일

| 경로 | 내용 |
|---|---|
| `Icons/icon_<kind>_<variant>_t<tier>.png` | 무기·갑옷 아이콘 24개(256px, 투명). kind는 weapon/armor, variant는 guardian/tracker/vanguard |
| `Icons/icon_coin.png`, `icon_potion.png`, `icon_herb.png`, `icon_relic.png` | 기타 아이콘 4개 |
| `Exports/loot_<kind>_<variant>_t<tier>_v001.glb` | 바닥 전리품 24개. 바닥에 눕힌 모양, 원점은 바닥. 366~2,326 삼각형, primitive 7 이하 |
| `Specifications/item_icons_v001.json` | 아이템별 아이콘·GLB 대응표 |

- 아이콘을 128px 칸으로 모은 아틀라스는 [인벤토리 UI v001](../Inventory_v001/README.md)의 `Atlas/`에 있다.

## 다시 만들기

```
blender -b --factory-startup --python tools/blender/make_item_icons.py -- C:/GitGit/gamesogong/Resources/UI/Items_v001
```

## 남은 QC

- **추적자 갑옷:** 위에서 보면 자루처럼 둥글다. 아이콘 크기에서는 띠와 버클로 구별된다.
- **바닥 전리품:** 눕힌 방향을 하나로 정했다. 게임에서 회전을 무작위로 주면 덜 반복돼 보인다.
