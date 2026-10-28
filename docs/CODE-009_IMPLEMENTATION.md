# CODE-009 오렌 3D 연결 및 검수

## 반영 내용

- 실행 로더와 빌드 후 복사 대상 매니페스트를 `WorldSet_v007/world_set_manifest_v007.json`으로 변경했다.
- `NpcBindings`에 `NPC_OREN → npc_oren`을 추가했다. 다른 장인은 기존 2D로 표시한다.
- 공용 NPC 경로에서 매니페스트의 걷기 1.15m/s·달리기 3.0m/s, 클립 대응, 사망 자세 유지 시점 및 청록 실루엣 `(0.75, 0.9, 0.85, 0.35)`을 사용한다. 허리 망치는 GLB 장식 그대로이며 손의 무기로 연결하지 않는다.
- 기존 `Artisan → staysAtHome`과 `BuildWorldVisuals`의 오렌 소유 건물 `HouseEntrance` 배치를 유지한다. 공방 중심의 고정 추정 좌표 대신 생성된 실제 입구로 이동한다.
- 이름표는 매니페스트 높이 **1.737m(약 1.74m)**를 읽어 `height * 47.76505 + 12`, 약 **94.968 화면 단위** 위에 배치한다. 대화 표시도 기존 이름표 높이 경로를 따른다.
- 작은따옴표 토글, 개별 로딩 실패 시 2D 대체, `world_npc_instances/draws/triangles`와 `cpu_npc_pose`는 공용 경로를 통해 오렌을 포함한다. 플레이어만 대상인 가림 투명화와 나리 배치 코드는 변경하지 않았다.

## 정적 확인 결과

- v007의 기존 30개 항목이 v006과 내용까지 동일하며 `npc_oren` 하나만 추가된 것을 확인했다.
- 기존 `check_code002.py`를 `MANIFEST_RELATIVE=Resources/Game/WorldSet_v007/world_set_manifest_v007.json`으로 지정해 실행했다. GLB 인덱스·스킨 웨이트·재질·텍스처·클립 및 개수 검사를 통과했다. 포함된 평지 배치 모형은 실제 생성 맵의 실행 검증이 아니다.
- 오렌 GLB의 31,748삼각형·10프리미티브·49뼈·8클립과 공용 클립 대응을 확인했다.
- 빌드 후 복사 스크립트를 아래 명령으로 검사했다. `-ValidateOnly`이므로 실제 복사는 수행하지 않았다.

```powershell
& ./SimpleGame/CopyWorldSet.ps1 -Repository 'C:/GitGit/gamesogong' -OutputDirectory 'C:/GitGit/gamesogong/x64/Debug' -ValidateOnly
```

- 변경 C++ 파일의 clang-format 검사 및 `git diff --check`를 수행했다. Resources 원본과 기존 IDE 변경은 보존했다.

## 사용자 실행 확인

1. 기존 Visual Studio 구성으로 빌드한다. 빌드 후 단계에서 v007 매니페스트와 GLB를 실행 폴더에 복사한다.
2. 기본 게임 공방 입구의 오렌을 확인한다. 청회색 상의·가죽 앞치마·회색 수염·허리 망치, 플레이어와의 크기 및 이름표·대화 높이를 살핀다.
3. P로 주민 공격을 켜 피격·반격·사망과 앞치마·망치의 관통 여부를 확인한다. 손에는 별도 무기가 없다.
4. 공방 뒤의 실루엣과 플레이어 접근 시 공방 투명화를 확인한다. 작은따옴표로 미라·예나·레온·도란·오렌의 2D/3D 전환을 확인한다.
5. NPC가 보이는 조건에서 실행 폴더 `performance-logs/profile-*.jsonl`의 NPC 처리 시간·인원·드로우콜을 비교한다. 다섯 인물이 모두 보이지 않으면 표시 인원 계측이 5보다 작을 수 있다.
6. 나리 배치와 `--render-2d`, `--test-3d`, `--tutorial` 회귀 동작을 확인한다.

**빌드·게임 실행·실제 GPU 측정·화면 검수는 수행하지 않았다.** 이름표의 시각적 간격, 실제 공방 입구 표시, 애니메이션 관통 및 회귀 실행은 사용자 확인 항목이다. 리소스 README의 알려진 머리카락 형태·고개 숙일 때 수염과 깃 접촉·달릴 때 망치 흔들림도 함께 확인한다.
