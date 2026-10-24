# 코딩 워크 전달 — 전체 게임용 기본 세트 v007

모델링은 완료했으며 게임 빌드·실행·성능 측정은 하지 않았다. 기존 파일을 보존하고 새 두 파일을 비교 테스트한다.

## 전달 파일

- 착용: `C:\GitGit\gamesogong\Resources\Characters\Human\GameParts_v007\Exports\hum_adult_game_worn_test_v007.glb`
- 기본 신체·맨발: `C:\GitGit\gamesogong\Resources\Characters\Human\GameParts_v007\Exports\hum_adult_game_body_test_v007.glb`
- 교체 공용 파츠: 같은 폴더의 `Exports\Parts\` 안 8개 GLB
- 규격/수치: `COMPATIBILITY.md`, `Specifications/glb_export_v007.json`, `validation_v007.json`

## 요청 프롬프트

```text
Resources/Characters/Human/GameParts_v007/README.md와 COMPATIBILITY.md를 읽고,
기존 3D 테스트에서 v007 착용 GLB와 기본 신체·맨발 GLB를 선택해 비교할 수 있게 해줘.
기존 v006 파일과 리소스는 보존해줘.

착용 GLB는 표시 기준 440,720정점/740,971삼각형,
기본 신체 GLB는 537,174정점/1,020,964삼각형이야.
두 파일은 같은 캐릭터의 대체 조합이므로 하나만 표시해줘.
각각 49 joints의 skin 하나와 hum_idle_relaxed/hum_walk_fwd/hum_run_fwd가 있어.
이름으로 클립을 선택하고 기존 속도·전환·보행 위상 규칙을 유지해줘.
root 이동이나 손목/엄지 회전을 중복 적용하지 마.

착용본은 가림 마스크가 이미 메시에서 반영돼 있어서 옷만 숨기면 신체가 비어 보여.
탈의 검수에는 기본 신체 GLB를 쓰고, 교체 기능 구현 시 독립 전체 파츠와 새 숨김 명세를 써줘.
MR 텍스처는 G=roughness, B=metallic, R=1이며 AO 맵으로 쓰지 마.
같은 모델/텍스처를 NPC마다 다시 읽지 말고 가능한 공유 로딩을 적용해줘.

가능한 기존 테스트 도구에서 1/10/20/40/100명으로 비교하고,
동일 카메라·조명·해상도·그림자 조건의 프레임 시간, CPU/GPU 시간,
드로우콜, 메모리를 구분해 기록해줘. v006와 v007은 별도 실행 조건으로 비교해줘.
실제 게임 실행/측정은 내가 할 수 있도록 테스트 방법과 변경 내용을 정리해줘.

기존 목깃 겹침과 접지 오차를 새 문제로 혼동하지 않도록
v007 README의 QC 내용을 참고하고, Resources 모델 원본은 수정하지 마.
```

이번 기본 세트에는 제작용 고밀도 파츠가 남아 있지 않다. 사용자가 선택한 파츠당 약 5만 정점 목표의 결과이므로, 실제 NPC 수에서의 성능과 LOD 필요성은 엔진 측정으로 판단한다. Blender/렌더에서 확인한 범위를 게임 실행 성능 결과로 보고하지 않는다.
