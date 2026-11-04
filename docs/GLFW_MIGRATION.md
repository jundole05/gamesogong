# FreeGLUT → GLFW 이전

2026-11-04. main의 기존 게임을 유지하면서 창·입력·루프와 의존성 빌드를 교체했다. 빌드·게임 실행·화면 검수·성능 측정은 수행하지 않았다.

## 범위와 환경

게임은 Windows의 GDI 글꼴, WIC 이미지 디코딩, 파일·프로세스 계측을 사용한다. 이번 결과는 **다른 Windows 개발 PC에서 소스만으로 재현하는 빌드**를 대상으로 한다. GLFW 소스 자체는 여러 운영체제를 지원하지만 게임 전체의 Linux/macOS 이식은 포함하지 않는다. MSVC 또는 clang-cl과 Windows SDK가 필요하며, 기존 솔루션은 VS 2022 v143 구성이다.

## 분석과 유지한 동작

| 항목 | 이전 구조 | GLFW 적용 |
|---|---|---|
| 창·컨텍스트 | FreeGLUT OpenGL 3.3 core | GLFW OpenGL 3.3 core, 같은 1280×720 초기 크기·한글 제목 |
| 기본 픽셀 포맷 | RGB double buffer, 시험만 기본 depth 요청 | RGB 8bit, alpha/stencil/MSAA 0, 시험 기본 depth 24bit 요청. 실제 선택은 드라이버에 따름 |
| 게임 지면·3D·스프라이트·효과·후처리·UI | 기존 렌더러 | 렌더 패스·셰이더·카메라·자산 변경 없음 |
| 일반 게임 루프 | 갱신 완료 뒤 16ms 타이머 예약, 이후 표시 | 같은 순서의 16ms 스케줄. 대기는 이벤트 대기 함수로 처리 |
| 3D 시험 | idle 기반 연속 갱신·표시 | 포커스 중 프레임 타이머 없이 연속 갱신·표시 |
| 게임 dt | 최대 0.05초 | 같은 제한 유지 |
| 한글 텍스트 | GDI private 갈무리11, 맑은 고딕 대체 | 기존 GameFont·GDI·아틀라스 그대로 유지 |
| 키보드 | ASCII 단발 callback, 반복 제외 | 바이트 키 어댑터, GLFW_REPEAT 제외, Shift 조합·키패드 처리 |
| 포인터 | 실제 창 픽셀에서 논리 UI 좌표 | GLFW 창 단위 → 실제 framebuffer 픽셀 → 기존 UI 논리 좌표 |
| 창 포커스 | 전경 프로세스 확인 | GLFW 창 focus callback. 입력 초기화 및 비활성 시 갱신 중지 |
| 종료 | close callback·중복 방지 | GL context를 유지한 채 GPU 쿼리·게임·텍스처·글꼴 정리 후 창 파괴 |

- 기본 framebuffer의 깊이 요청은 시험 모드에만 있다. 본 게임의 깊이는 기존 자체 FBO가 담당한다.
- GLFW 기본 설정이 결과를 바꾸지 않도록 sRGB·MSAA를 새로 켜지 않는다. 투명 창·고성능 GPU 강제 선택도 추가하지 않는다.
- `SetProcessDPIAware()`를 GLFW 초기화 전에 호출하여 기존 Windows DPI 정책을 유지한다. 렌더러는 framebuffer 실제 크기를 사용한다. 마우스는 창 단위와 framebuffer 단위가 다른 환경에서도 같은 경로로 변환한다.
- Shift+`=`의 `+`, Shift+`,`의 `<`, Shift+`.`의 `>`, 각종 월드 토글 기호와 키패드를 변환한다. Shift를 먼저 놓아도 **누를 때 기억한 코드**를 해제하여 키가 붙지 않게 한다. 문자 입력용 callback을 이동 키에 사용하지 않아 한글 IME 문자 입력으로 이동이 중복되지 않는다. 현재 게임에는 자유 문장 입력 UI가 없다.
- 창 이탈·리사이즈 시 포인터 누름을 취소하고, focus 해제 시 키·드래그를 초기화한다. 최소화 상태는 이벤트를 기다려 불필요한 반복 렌더를 피한다. 창 노출/크기 변경의 refresh 요청은 기존 화면을 다시 그린다.
- 기존 `--tutorial`, `--render-2d`, `--test-3d`, `--world-seed=숫자`, 좌클릭 방향 공격, 1~5 디버그 순간이동을 유지한다. 시험 모드의 Esc는 창 종료다.

### VSync와 성능 비교의 한계

기본은 `glfwSwapInterval(0)`이며 일반 게임은 16ms 스케줄만 사용한다. `--swap-interval=1`로 수직 동기화를 요청할 수 있다. `0`과 `1`만 허용한다.

이전 FreeGLUT 코드는 swap interval을 명시하지 않았고 당시 드라이버 설정을 측정하지 않았다. 이전과 비교할 때 VSync·드라이버 강제 설정·해상도·Release 구성·맵 시드·캐릭터 수·애니메이션 상태를 맞춰야 한다. 요청한 swap interval을 드라이버가 그대로 따르는지도 실행 결과로 확인해야 한다. **코드 구조를 유지한 것만으로 동일 FPS나 픽셀 결과를 실측 확인했다고 말할 수 없다.**

시작 `window_backend` 계측 이벤트에는 GLFW 버전, 요청 swap interval, 갱신 간격, 시험 제한 설정, 실제 framebuffer 크기를 기록한다. 기존 실제 GPU·FPS·프레임 시간·CPU/GPU·드로우콜·메모리 계측을 그대로 사용한다. `glfw_error`는 오류 번호를 이벤트로, 상세 설명을 디버거 출력으로 기록한다. CMD에 매 프레임 로그를 추가하지 않는다.

## 라이브러리와 소스

- [GLFW 3.5.1 공식 릴리스](https://github.com/glfw/glfw/releases/tag/3.5.1)
- [GLEW 2.3.1 공식 릴리스](https://github.com/nigels-com/glew/releases/tag/glew-2.3.1)
- 공식 ZIP·개별 파일 해시와 주소: `SimpleGame/Dependencies/source-lock.json`. 원본 소스 1893개 파일을 보존한다. 외부 소스에는 `.gitattributes`의 줄끝 자동 변환 예외를 적용하여 다른 PC의 `core.autocrlf` 설정과 관계없이 원본 바이트·해시를 보존한다.
- GLFW SHA-256: `ea79bc5feffc254c87291980c2d0bce9acebb68c4983b79f961dcd2cb8a611a0`
- GLEW SHA-256: `09e0083ae46930aba9b53e72c92ee1a557e24ed393526fec26cb0ebabd834720`
- 과거에는 GLEW 헤더와 사전 컴파일 라이브러리를 따로 가지고 있었다. 이제 같은 공식 배포의 헤더·소스를 함께 빌드한다. 기존 `Dependencies/glew.h` 경로는 작은 래퍼로 유지한다.
- 네이티브 프로젝트는 필요한 Win32 공용·백엔드 C 소스 21개와 GLEW 소스 1개를 `WindowDependencies.lib`로 빌드한다. CMake는 공식 GLFW 타깃과 자체 정적 GLEW 타깃을 사용한다.
- 두 방식 모두 현재 아키텍처·구성으로 라이브러리를 생성하고 MSVC CRT를 `/MT` 또는 `/MTd`로 맞춘다. FreeGLUT/GLFW/GLEW DLL이나 사전 컴파일 `.lib`를 구할 필요가 없다. Release 배포에 Visual C++ 재배포 DLL도 별도로 필요하지 않다. 운영체제 시스템 DLL과 OpenGL 드라이버는 필요하다.
- GLFW/GLEW 라이선스는 실행 폴더의 `licenses/`로, 갈무리11 라이선스는 해당 Fonts 폴더로 복사한다.
- 기존 사전 컴파일 파일은 보존했으나 새 링크 구성에서는 사용하지 않는다. Resources 원본은 변경하지 않았다.

## 빌드 방법

### 기존 Visual Studio 솔루션

1. VS 2022의 C++ 데스크톱 개발, MSVC v143, Windows SDK를 설치한다.
2. `SimpleGame.sln`을 열고 `SimpleGame`을 시작 프로젝트로 선택한다.
3. x64 또는 Win32, Debug 또는 Release로 빌드한다. 소스 의존성 프로젝트가 자동 선행 빌드된다.
4. 빌드 출력의 `SimpleGame.exe`를 실행한다. 기존 `.vcxproj.user` 개인 설정은 수정하지 않았다.

### CMake

CMake 3.24 이상을 PATH에 추가하거나 VS의 CMake 기능을 사용한다. 저장소 루트에서:

```powershell
cmake --preset windows-x64
cmake --build --preset windows-x64-release
.build/cmake/windows-x64/bin/Release/SimpleGame.exe --world-seed=12345
```

- x86: configure `windows-x86`, build `windows-x86-release` 또는 `windows-x86-debug`.
- x64 Debug: build `windows-x64-debug`.
- 다른 VS 버전의 기본 생성기: `cmake -S . -B build -A x64`, 이어서 `cmake --build build --config Release`.
- clang-cl: VS에 해당 도구를 설치하고 `cmake -S . -B build-clang -A x64 -T ClangCL`로 별도 빌드 폴더를 사용한다. 실제 clang-cl 빌드는 이번에 실행하지 않았다.
- 이전 바이너리와 소스 빌드 결과를 섞지 않도록 `.build` 또는 별도 `build` 디렉터리를 사용한다.

양쪽 빌드는 `CopyRuntimeAssets.ps1`을 호출한다. CMake도 실행 파일이 최신인 경우를 포함해 매번 복사 타깃을 실행하므로 GLB·PNG·폰트만 갱신한 뒤 빌드해도 적용된다. 이 스크립트는 기존 `CopyWorldSet.ps1`을 재사용하여 v020 월드와 UI·Fonts를 복사하고, 기존 3D 시험 GLB·모니터링 HTML/서버·셰이더·라이선스를 추가한다. 복사된 모니터 서버는 같은 폴더의 JSON을 기본으로 읽으므로 Release/CMake 출력에서도 동작한다. 저장소 원본에서 실행하는 기존 x64/Debug 기본 경로와 `--snapshot` 지정도 유지한다. 네이티브 MSBuild의 기존 `CopyWorldSetAssets` 타깃 이름은 호환성을 위해 유지한다. 실행 파일과 부속 폴더를 함께 옮기면 작업 디렉터리와 무관하게 주요 자산을 읽는다. 오래된 미사용 Renderer의 상대 셰이더 경로를 위해 CMake 디버거 작업 디렉터리는 실행 폴더로 지정했다.

### 선택적인 입력 단위 검사

실제 `WindowInput.h`를 호출하는 C++ 검사 프로그램을 제공한다. GLFW 창과 GPU는 필요 없지만 컴파일은 사용자가 한다.

```powershell
cmake --preset windows-x64 -DGAMESOGONG_BUILD_INPUT_TESTS=ON
cmake --build --preset windows-x64-release
ctest --test-dir .build/cmake/windows-x64 -C Release --output-on-failure
```

이 프로그램은 영문 키, Shift 숫자·기호, 키패드 NumLock, 제어 키를 검사한다. 이번 작업 중에는 이 C++ 검사도 빌드·실행하지 않았다.

## 수행한 검증

- 공식 배포 ZIP 해시와 vendored 파일 1893개 해시 일치.
- 네이티브와 CMake의 게임 소스 29개 일치. 네이티브 의존성 소스 22개가 공식 GLFW Win32 CMake 목록 및 GLEW와 일치.
- MSBuild import/preprocess 8개 구성 평가. **컴파일·링크 타깃을 실행한 검사가 아니다.**
- CMake 프리셋 JSON·목록 읽기 성공. 실제 configure/compiler 탐지·빌드·링크는 실행하지 않았다.
- 창 단위·실제 framebuffer·논리 UI 좌표의 25개 독립 계산 및 레터박스 제외 검사.
- 포커스·반복 키·키 해제 기억·마우스·종료 순서·타이머의 소스 연결 검사.
- 리소스 복사 `-ValidateOnly` 통과. 실제 실행 폴더 복사 결과는 빌드 후 확인한다.
- CODE-022/023의 PNG·GLB·갈무리11 private GDI 등록·문구 폭·인벤토리 배치 검사. 기존 글꼴 파일과 렌더링 설정을 유지한다.
- 오래된 `Renderer.cpp`의 한글 주석만 CP949에서 UTF-8로 무손실 변환하여 전체 UTF-8 빌드와 맞췄다.
- 프로젝트 C++ 코드 형식 및 diff 검사. 외부 배포 소스에는 형식을 적용하지 않았다.

재실행:

```powershell
python -X utf8 tools/check_glfw_migration.py
powershell -NoProfile -File SimpleGame/CopyRuntimeAssets.ps1 -Repository . -OutputDirectory .build/verify-assets -ValidateOnly
```

## 사용자가 실행해서 확인할 것

1. 깨끗한 다른 Windows PC에서 네트워크 없이 x64 Release 빌드. 필요하면 Win32·Debug도 빌드한다. 별도 GLFW/GLEW DLL 없이 실행되는지 확인한다.
2. 기본 게임과 `--render-2d`, `--tutorial`, `--test-3d`, 고정 맵 시드를 실행한다.
3. WASD·회피·좌클릭 방향 공격·1~5 순간이동·대화 선택·인벤토리 클릭/드래그·Shift 기호 토글을 확인한다. 특히 시험의 `+`, `<`, `>`를 확인한다.
4. 창 밖으로 드래그해 떼기, Shift를 먼저 놓기, 이동 중 Alt+Tab, 최소화·복원, 창 닫기, 시험 Esc 종료를 확인한다.
5. Windows 100/150/200% 배율, 가로·세로 창, 다른 DPI 모니터에서 글꼴 선명도·한글·이름표·인벤토리·HUD 초상화와 포인터 위치를 확인한다.
6. 이전 FreeGLUT 빌드와 같은 해상도·시드·상태에서 스크린샷을 비교한다. 3D 패스·가림·후처리·물·그림자·UI를 본다.
7. 같은 GPU·Release·VSync 설정에서 프레임 시간·CPU/GPU·드로우콜·메모리를 비교한다. `--test-3d`의 같은 모델·인원·대기/걷기/달리기 조건으로 비교한다. 기본 swap interval 0과 필요 시 `--swap-interval=1`을 구분한다.
8. 실행 폴더의 Fonts 복사본을 잠시 빼고 재시작해 맑은 고딕 대체를 확인한 뒤 복구한다. 모니터링 HTML과 JSON 갱신도 확인한다.

**미실행 검증:** 게임·의존성 C/C++ 빌드/링크, C++ 입력 검사 실행, 새 PC 실행, 실제 GLFW 컨텍스트·드라이버, 화면·폰트·입력·모니터링 회귀, 성능 측정. 소스상 렌더링 경로 유지와 실측 동등성은 구분한다.
