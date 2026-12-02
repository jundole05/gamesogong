# 시작 오프닝 영상

게임을 켜면 시작 화면이 나오기 전에 30초짜리 3D 영상이 나온다. 글자는 없다. Enter·Esc·Space로 건너뛰고,
영상이 끝나거나 건너뛰면 시작 화면의 로고가 서서히 나타난다. 영상 밑에는 시작 화면 음악(`title`)이 흐른다.

- 영상: `Resources/Video/opening_v001.mp4` (H.264, 1280×720, 30fps, 소리 없음)
- 만든 스크립트: [`tools/blender/make_opening_film.py`](../tools/blender/make_opening_film.py) (Blender 5.2, EEVEE)
- 재생 코드: `SimpleGame/OpeningVideo.cpp` (Windows Media Foundation으로 풀어 OpenGL 텍스처에 올린다)
  - 파일이 없거나 풀 수 없으면 영상 없이 바로 시작 화면이 나온다. `--test` 실행에서는 틀지 않는다.
  - 실행 리소스 복사(`CopyRuntimeAssets.ps1`)에 `Resources/Video`를 더했다.

## 장면(30fps, 900프레임) — v002 다시 만들기

처음 판(게임 저다각형 자산 배치)은 어색해서 버리고, 참고 영상처럼 **영상 전용 물체를 새로 만들고 실사 하늘 사진(HDRI)과
사진 질감으로 비추는** 방식으로 다시 만들었다. 얕은 초점(매크로 렌즈 느낌)과 움직임 흐림을 쓴다.

| 프레임 | 장면 |
|---|---|
| 1–180 | 어둠 속 이끼 낀 바위 위에 세라프 수정이 떠 있고, 작은 수정 조각들이 돌고, 빛 속에 먼지가 떠다닌다 |
| 181–360 | 노을 지는 들판에서 수백 개의 종이 등불이 하늘로 떠오른다 |
| 361–540 | 나무 탁자 위 손으로 만든 듯한 여울목 축소 모형: 강, 다리, 불 켜진 창, 줄 전등, 침엽수 |
| 541–720 | 언덕의 이끼 바위에 꽂힌 검 주위로 수정 조각이 돈다 |
| 721–900 | 조각들이 검으로 모이고 칼날이 빛나 화면이 하얗게 번진다 |

사진 자산은 Poly Haven의 CC0(출처 표기 불필요) 자료다: `qwantani_dusk_2`(HDRI), `rock_face`, `forest_ground_04`,
`wood_table_001`. 저장소에는 넣지 않고, 스크립트가 처음 실행될 때 `_film_assets/`에 받는다.

## 다시 만들기

```
blender -b --factory-startup --python tools/blender/make_opening_film.py -- Resources/Video
```

미리보기 5장만 빠르게 보려면 끝에 `preview`를 붙인다(`<out_dir>/preview/`에 JPEG).

## 점검

- 미리보기 5장을 렌더해 눈으로 확인했다. MSVC `cl /Zs` 문법 점검 오류 없음.
- 게임 빌드와 실행, 게임 안 재생 확인은 하지 않았다.
