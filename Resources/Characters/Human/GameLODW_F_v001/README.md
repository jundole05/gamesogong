# 성인 여성 체형 키트 v001

**상태: 제작 완료, 사용자 QC 대기.** [성인 LODW v010](../GameLODW_v010/README.md)에서 여성 체형을 만들었다. 2026-10-28 사용자 결정으로 미뤘던 여성 체형을 앞당겼다. 여성 NPC는 이 키트로 만든다. 첫 인물은 [미라 v002](../NPC/Mira_v002/README.md)다.

## 만든 방식

[`make_female_kit.py`](../../../../tools/blender/make_female_kit.py)가 **위치만으로 계산하는 변형**을 모든 파츠(피부, 옷, 신발, 머리카락)의 정점과 모든 뼈의 머리·꼬리에 똑같이 적용한다.
- 파츠끼리 맞닿는 접합 정점은 변형 뒤에도 같은 자리에 있어 틈이 생기지 않는다.
- 뼈도 같이 옮기므로 남성 키트의 게임 클립 8개를 그대로 쓴다. 리그의 뼈 49개와 이름이 같다.

| 부위 | 변화 |
|---|---|
| 키 | 전체 0.955배(머리 꼭대기 1.65m, 골반 0.84m) |
| 어깨 | 팔 전체를 안쪽으로 3cm 옮김(어깨 관절 x 0.185 → 0.150m) |
| 가슴·허리·엉덩이 | 가슴 둘레 -8%, 가슴 앞 볼륨, 허리 -11%(옆)/-7%(앞뒤), 엉덩이 +7% |
| 팔·손 | 팔 굵기 -13%, 손 크기 -8% |
| 다리·목 | 다리 굵기 -6%, 목 둘레 -12% |
| 머리 | 턱 좁게, 얼굴 아래쪽 짧게, 눈 영역 1.24배, 코 작게, 정수리 낮게, 눈썹뼈 부드럽게. 목 접합부에서는 0이 되는 머리 전용 변형 |

## 파일

- 키트 Blender: [Examples/hum_adult_f_lodw_v001.blend](Examples/hum_adult_f_lodw_v001.blend)
  - 리그 `rig_hum_adult_f_v001`, 클립 9개(게임 8 + QC 1)
  - 파츠 `hum_adult_f_*_lodw_v001`: 머리, 묶은 머리, 몸통, 팔, 다리, 손, 신발, 작업 상의, 하의
- 수치: [Specifications/female_kit_v001.json](Specifications/female_kit_v001.json)
- 미리보기:
  - [4방향](Previews/female_kit_v001_views.png): 작업 상의와 하의를 입은 상태
  - [게임 카메라](Previews/female_kit_v001_game.png)

텍스처는 v010을 그대로 쓴다. 얼굴은 인물마다 [`face_paint.py`](../../../../tools/blender/face_paint.py)로 새로 그리고, 머리카락은 [`hair_gen.py`](../../../../tools/blender/hair_gen.py)로 만든다.

## 다시 만들기

```
blender -b --factory-startup --python tools/blender/make_female_kit.py -- Resources/Characters/Human/GameLODW_F_v001
```

## 남은 QC

- **검:** 이 키트에는 검이 없다. 손 뼈가 움직여, 뼈에 붙은 검을 다시 맞추는 계산이 아직 맞지 않는다. 검이나 활을 드는 여성 NPC를 만들 때 해결한다.
- **작업 상의:** 남성용 옷을 변형한 것이라 어깨가 조금 부풀어 보인다. 여성 NPC 옷은 인물별 생성기로 다시 만드는 것이 기본이다.
- **클립:** 남성 클립을 그대로 써서 걸음걸이와 자세는 남성과 같다. 여성용 대기·걷기 클립은 나중 과제다.
- **사망 클립:** 골반 높이가 4cm 낮아져 바닥과의 접촉이 조금 달라질 수 있다. 미리보기에서는 문제가 보이지 않았다.
