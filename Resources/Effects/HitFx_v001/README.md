# 타격감 연출 v001 — 이펙트 그림과 데미지 숫자

**상태: 리소스 준비 완료, 게임 연결 전.** 연결 작업은 [CODE-025](../../../docs/coding-requests/CODE-025_hit_feedback.md)다.

- 모두 직접 그렸다. 게임 그림체에 맞춰 면이 나뉜 낮은 다각형 느낌으로 그렸다.
- 만든 스크립트: [`tools/ui/make_hit_fx.py`](../../../tools/ui/make_hit_fx.py)(Python과 Pillow)
- 모든 수치(프레임 수, 초당 프레임, 섞는 방식, 월드 크기, 색 입히기 규칙)는 [매니페스트](fx_manifest_v001.json)에 있다.

![미리보기](Preview/hit_fx_preview_v001.png)

## 시트(`Sheets/`, 가로로 이어 붙인 프레임)

| 이름 | 쓰는 곳 | 섞는 방식 |
|---|---|---|
| `slash_trail` | 검 휘두르기 궤적(6프레임) | 더하기 |
| `hit_flash` | 모든 타격 순간의 섬광(5프레임) | 더하기 |
| `burst_fur` | 늑대를 벨 때 털 조각 | 보통 |
| `burst_jelly` | 슬라임을 벨 때 젤리 방울 | 보통 |
| `burst_smoke` | 그림자를 벨 때 검은 연기 | 보통 |
| `burst_spark` | 약탈자를 벨 때 금속 불꽃 | 더하기 |
| `burst_chip` | 그 밖의 적에 쓰는 기본 파편 | 더하기 |
| `defeat_dust` | 적이 쓰러질 때 먼지(적 색으로 곱해도 됨) | 보통 |
| `defeat_smoke` | 그림자 적이 쓰러질 때 연기 | 보통 |
| `dodge_dust` | 회피할 때 발밑 흙먼지 | 보통 |
| `loot_sparkle` | 떨어진 전리품의 반짝임(반복, 등급 색으로 곱함) | 더하기 |

## 파티클(`Particles/`)

`fur`, `jelly`, `smoke`, `spark`, `chip` 다섯 종류이고, 종류마다 4장이다. 파티클 시스템이 있으면 `burst_*` 시트 대신 이것을 흩뿌린다. 개수, 속도, 중력, 수명은 매니페스트에 있다.

## 화면(`Screen/`)

- `hurt_vignette.png`: 플레이어가 맞을 때 화면 가장자리를 붉게 덮는다. 화면 전체로 늘려 그린다.

## 데미지 숫자(`Font/`)

- 글자 그림 묶음 네 종류: `normal`(일반, 흰 노랑), `critical`(치명타, 주황, 더 큼), `player`(플레이어가 받은 피해, 빨강), `heal`(회복, 초록)
- 글자: `0123456789+-!`. 글자마다 위치와 `advance`(다음 글자까지 간격)가 매니페스트 `font`에 있다.
- 낱말 그림: `치명타`, `회피`, `빗나감`
- 글꼴: 갈무리11(SIL OFL 1.1, `Resources/Fonts/Galmuri11`)로 픽셀 글자를 그리고 키웠다.

## 다시 만들기

```
python tools/ui/make_hit_fx.py
```
