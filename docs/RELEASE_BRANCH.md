# 제출용 release 브랜치 운영

교수님께 제출하는 게임은 `release` 브랜치를 Release 구성으로 빌드한 것이다.

## 두 브랜치의 차이

- `main`: 개발 브랜치. 개발용 기능이 켜져 있다.
- `release`: `main`에 **`SimpleGame/BuildOptions.h`의 `DevTools = false` 커밋 하나**만 얹은 브랜치.

`DevTools`가 끄는 것:

- 디버그 순간이동 키(1~5 마을, Shift+1~4 새 지역)
- 디버그 경제 키(Shift+5 가까운 마을 금고 약탈 시작, Shift+6 하루 세금 정산)
- 디버그 전투 키(Shift+7 가까이에 보스 등장, Shift+8 나흘 지나기: 몬스터 성장 확인)
- 디버그 장비 키(Shift+9 다음 장비 한 벌 입기. 입고 있던 장비는 사라진다)
- 성능 로그 기본 기록(`performance-logs`). 꺼진 상태에서도 환경 변수 `ERMARIN_PROFILE=1`이면 기록한다.

브라우저 월드 모니터(`monitoring/world-state.json` 기록과 메인 게임 진입 시 브라우저 자동 열기)는
`DevTools`와 상관없이 두 브랜치 모두에서 동작한다. Python(`py -3` 또는 `python`)이 있어야 화면이 열린다.
Python을 찾지 못하면 게임 안에 "월드 모니터를 열지 못했습니다" 알림이 한 번 나온다.

## 규칙

1. 버그 수정과 기능 추가는 항상 `main`에서 한다.
2. 제출 전에 `release`로 옮겨 `main`을 병합한다: `git switch release` → `git merge main`.
   `main`에서 `BuildOptions.h`의 그 줄을 바꾸지 않는 한 충돌 없이 `false`가 유지된다.
3. `release`에서 직접 코드를 고치지 않는다. 급히 고쳤다면 같은 수정을 `main`에도 넣는다.
4. 제출 빌드는 `release` 브랜치, Release x64 구성. 실행해서 디버그 키가 듣지 않는지 확인한다.

## 제출 패키지 만들기

게임을 고칠 때마다 다시 묶을 필요 없이, 제출 직전에 한 번만 한다.

1. `git switch release` → `git merge main` (위 규칙 2).
2. Visual Studio에서 `SimpleGame`을 **Release | x64**로 빌드한다.
3. 저장소 루트에서 실행한다:

   ```powershell
   powershell -NoProfile -ExecutionPolicy Bypass -File tools\release\PackageRelease.ps1
   ```

   - `dist\Ermarin\`(게임 폴더)와 `dist\Ermarin.zip`이 생긴다. `dist/`는 커밋하지 않는다.
   - 빌드 때와 같은 `SimpleGame\CopyRuntimeAssets.ps1`로 빈 폴더를 새로 채우므로, 빌드 폴더에 남은
     예전 월드셋·저장·로그·캐시는 들어가지 않는다. 실행 파일만 빌드 폴더에서 가져온다.
   - `docs/PLAYER_README.md`가 `README.txt`로 들어간다(교수님용 실행·조작·모니터 안내).
   - `--test-3d` 시험 모드 전용 사람 모델(약 200MB)은 뺀다. 넣으려면 `-IncludeTest3D`.
   - release 브랜치가 아님, `DevTools`가 false가 아님, 커밋 안 한 변경, 실행 파일보다 새 소스,
     코드가 경로로 직접 쓰는 리소스 누락이 있으면 경고를 출력한다. 경고가 없어야 한다.
4. `dist\Ermarin\SimpleGame.exe`를 직접 실행해 새로 시작 → 저장 → 이어하기, 모니터 열림,
   디버그 키(1~5, Shift+1~8)가 듣지 않는지 확인한 뒤 zip을 제출한다.
   자세한 순서는 [REGRESSION_CHECKLIST.md](REGRESSION_CHECKLIST.md).

## 주의: 이름이 `Release` 폴더와 겹친다

저장소에 `Release` 폴더가 있어 Windows에서는 `git checkout release`, `git diff main release`처럼 쓰면
폴더 이름과 헷갈린다는 오류가 난다. 브랜치 전환은 `git switch release`, 비교는
`git diff refs/heads/main refs/heads/release`처럼 쓴다.
