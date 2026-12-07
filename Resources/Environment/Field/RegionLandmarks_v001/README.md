# 지역 표지물 v001 — 새 지역 4곳의 멀리서 보이는 표지물

- 바깥 지역마다 하나씩, 지역으로 가는 길 끝에 세우는 큰 정적 메시다.
- 마을 건물 스크립트의 도우미 함수와 재질을 그대로 쓴다([`make_region_landmarks.py`](../../../../tools/blender/make_region_landmarks.py)).
- 앞면 +Y(들어오는 길 쪽), 원점은 바닥 가운데. 게임 배치는 `WorldSetFieldProps.cpp`, 자리는 `WorldLayout.h` `LandmarkSites`.

| 키 | 지역 | 표지물 | 삼각형 | 크기(폭×깊이, 높이) |
|---|---|---|---:|---|
| `old_fortress` | 옛 성채 폐허 | 무너진 성벽 두 줄, 성문 기둥, 총안과 흉벽이 있는 네모 망루, 부서진 지붕틀과 찢긴 깃발 | 904 | 8.2×8.5m, 11.0m |
| `seraph_fall` | 세라프 추락지 | 그을린 구덩이에 비스듬히 박힌 흰 선체(금빛 띠, 찢겨 열린 끝), 깃털 판 날개, 하늘색 수정 무리 | 2652 | 11.3×12.0m, 6.6m(땅속 2.4m) |
| `mist_marsh` | 안개 늪지 | 고인 물웅덩이, 판자가 빠진 낡은 나루와 등불 기둥, 반쯤 잠긴 나룻배, 물에 잠긴 고목 셋, 갈대 | 2042 | 10.0×9.8m, 8.0m |
| `ember_highland` | 잿불 고원 | 바위를 쌓은 언덕, 버팀목을 댄 동굴 입구, 입구로 흘러나온 잿불과 갈라진 틈의 불빛 | 2900 | 9.0×10.1m, 8.6m |

## 다시 만들기

```
blender -b --factory-startup --python tools/blender/make_region_landmarks.py -- Resources/Environment/Field/RegionLandmarks_v001
```

## 미리보기

[4종](Previews/region_landmarks_v001.png)
