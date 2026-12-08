# 빠른 이동 표지석·지역 의뢰 게시판 v001

- 마을과 새 지역에 세우는 빠른 이동 표지석, 그리고 지역 의뢰를 받는 게시판이다.
- 마을 건물 스크립트의 도우미 함수와 재질을 그대로 쓴다([`make_travel_props.py`](../../../../tools/blender/make_travel_props.py)).
- 정적 메시, 앞면 +Y, 원점은 바닥 가운데. 배치는 `WorldSetFieldProps.cpp`, 동작은 `FirstLevelTravel.cpp`.

| 키 | 소품 | 삼각형 | 크기(폭×깊이, 높이) |
|---|---|---:|---|
| `waystone` | 계단식 받침 위의 깎은 선돌, 앞면과 꼭대기의 하늘색 수정, 룬 홈 | 308 | 2.0×1.7m, 3.4m |
| `quest_board` | 작은 지붕을 얹은 판자 게시판, 꽂힌 의뢰서 다섯 장, 등불 | 300 | 2.4×0.8m, 2.4m |

## 다시 만들기

```
blender -b --factory-startup --python tools/blender/make_travel_props.py -- Resources/Environment/Field/TravelProps_v001
```

## 미리보기

[2종](Previews/travel_props_v001.png)
