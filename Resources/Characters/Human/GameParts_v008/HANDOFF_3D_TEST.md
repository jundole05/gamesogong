# 코딩 워크 테스트 — 성인 머리·헤어 v008

먼저 같은 폴더의 README.md, COMPATIBILITY.md를 읽는다. 기존 v007 테스트를 유지하고 아래 세 파일을 선택 가능한 교체 조합으로 추가한다. 세 파일을 동시에 같은 캐릭터 위에 표시하지 않는다.

| 조합 | Exports 아래 파일 | 의미 |
|---|---|---|
| B | hum_adult_B_calm_short_test_v008.glb | 새 얼굴 + 기존 짧은 헤어 |
| C | hum_adult_C_original_tied_test_v008.glb | 기존 얼굴 + 새 묶은 헤어 |
| D | hum_adult_D_calm_tied_test_v008.glb | 새 얼굴 + 새 묶은 헤어 |

경로 기준은 `C:/GitGit/gamesogong/Resources/Characters/Human/GameParts_v008/Exports/`다. 비교 A는 기존 v007 착용 GLB를 사용한다. 독립 공용 파츠는 Exports/Parts에 있으며 새 머리/헤어 각각 1개다. 본 조합의 캐릭터 외형을 실제 NPC에게 배정하는 게임 데이터는 변경하지 않았다.

세 파일은 각 49개 joint의 skin 1개와 hum_idle_relaxed / hum_walk_fwd / hum_run_fwd를 포함한다. 이름으로 클립을 선택하고 기존 위상·블렌딩·이동 규칙을 유지한다. 새 뼈·물리·표정이 추가됐다고 가정하지 않는다. 내장 PBR 텍스처를 사용하고 헤어 UV의 REPEAT 샘플러를 유지한다. MR의 R은 AO가 아니다.

네 조합의 정면·측면·후면과 대기/걷기/달리기를 같은 조명·거리에서 비교한다. 새 묶음은 짧아 정면에서 잘 보이지 않으므로 후면도 확인한다. v007의 기존 목깃 겹침/접지 오차와 v005 짧은 헤어의 두피 내부 겹침은 README의 기존 QC로 구분한다.

Resources 모델 원본은 수정하지 않는다. 이 모델링 작업에서는 게임 빌드·실행·성능 측정을 수행하지 않았다. 실제 게임 적용 및 테스트 실행은 코딩 워크/사용자 범위다.
