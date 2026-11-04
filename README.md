# 에르마린의 잔광

Windows용 OpenGL 3.3 RPG 프로토타입. GLFW·GLEW의 공식 소스를 저장소에 포함하며 빌드 시 정적으로 링크한다. 외부 FreeGLUT/GLFW/GLEW DLL을 따로 내려받거나 PATH에 설치할 필요가 없다.

## 필요한 개발 환경

- Windows 10/11, Visual Studio 2022의 **C++를 사용한 데스크톱 개발**, MSVC v143, Windows SDK.
- CMake 방식은 CMake 3.24 이상. Visual Studio의 **Windows용 C++ CMake 도구**로도 사용할 수 있다.
- OpenGL 3.3 코어 이상을 지원하는 GPU 드라이버.
- 저장소의 Resources 자산도 함께 준비한다. Blender 원본은 실행에 필요 없다.

## 빌드

기존 방식: `SimpleGame.sln`을 열고 `SimpleGame`을 시작 프로젝트로 선택해 x64/Win32, Debug/Release로 빌드한다. `WindowDependencies` 프로젝트가 같은 구성으로 자동 빌드된다.

CMake 방식(명령 프롬프트의 저장소 루트):

```powershell
cmake --preset windows-x64
cmake --build --preset windows-x64-release
```

실행 파일은 `.build/cmake/windows-x64/bin/Release/SimpleGame.exe`에 생성된다. 32비트는 `windows-x86`, 디버그는 `windows-x64-debug` / `windows-x86-debug` 빌드 프리셋을 사용한다. 다른 Visual Studio 버전은 프리셋 대신 `cmake -S . -B build -A x64`로 해당 환경의 기본 생성기를 사용한다. clang-cl은 Visual Studio 생성기의 `-T ClangCL`로 선택할 수 있다. MinGW 및 Linux/macOS용 게임 전체 빌드는 현재 지원하지 않는다.

빌드 과정에서 실행 폴더에 월드·시험 GLB, UI PNG, 갈무리11 및 라이선스, 모니터링 페이지·서버, 셰이더와 외부 라이선스가 복사된다. 실행 파일과 복사된 폴더를 함께 배포한다. 동봉 소스만 사용하므로 빌드 중 네트워크 연결이 필요 없다. Debug 실행 파일보다 Release 실행 파일을 배포한다.

기본 실행, `--tutorial`, `--render-2d`, `--test-3d`, `--world-seed=12345` 인수는 그대로 사용할 수 있다. VSync 비교가 필요하면 `--swap-interval=1`을 사용한다(기본 0).

## 검수와 상세 안내

[GLFW 이전 분석·빌드·검수 안내](docs/GLFW_MIGRATION.md), [의존성 버전·라이선스](SimpleGame/Dependencies/README.md), [개발 규칙](AGENTS.md)을 참고한다. 소스 정적 검사와 실제 빌드·실행 결과는 구분한다. 게임 빌드·실행·화면 및 성능 측정은 사용자가 수행한다.
