# 제출용 release 브랜치 운영

교수님께 제출하는 게임은 `release` 브랜치를 Release 구성으로 빌드한 것이다.

## 두 브랜치의 차이

- `main`: 개발 브랜치. 개발용 기능이 켜져 있다.
- `release`: `main`에 **`SimpleGame/BuildOptions.h`의 `DevTools = false` 커밋 하나**만 얹은 브랜치.

`DevTools`가 끄는 것:

- 디버그 순간이동 키(1~5 마을, Shift+1~4 새 지역)
- 성능 로그 기본 기록(`performance-logs`). 꺼진 상태에서도 환경 변수 `ERMARIN_PROFILE=1`이면 기록한다.

브라우저 월드 모니터(`monitoring/world-state.json` 기록과 메인 게임 진입 시 브라우저 자동 열기)는
`DevTools`와 상관없이 두 브랜치 모두에서 동작한다. Python(`py -3` 또는 `python`)이 있어야 화면이 열린다.

## 규칙

1. 버그 수정과 기능 추가는 항상 `main`에서 한다.
2. 제출 전에 `release`로 옮겨 `main`을 병합한다: `git switch release` → `git merge main`.
   `main`에서 `BuildOptions.h`의 그 줄을 바꾸지 않는 한 충돌 없이 `false`가 유지된다.
3. `release`에서 직접 코드를 고치지 않는다. 급히 고쳤다면 같은 수정을 `main`에도 넣는다.
4. 제출 빌드는 `release` 브랜치, Release x64 구성. 실행해서 디버그 키가 듣지 않는지 확인한다.

## 주의: 이름이 `Release` 폴더와 겹친다

저장소에 `Release` 폴더가 있어 Windows에서는 `git checkout release`, `git diff main release`처럼 쓰면
폴더 이름과 헷갈린다는 오류가 난다. 브랜치 전환은 `git switch release`, 비교는
`git diff refs/heads/main refs/heads/release`처럼 쓴다.
