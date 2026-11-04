# 창·OpenGL 로더 소스 의존성

2026-11-04. GLFW 3.5.1 / GLEW 2.3.1의 공식 소스 배포를 원본 그대로 포함한다. `source-lock.json`에 배포 주소, GitHub 릴리스의 SHA-256과 추출 파일별 SHA-256을 기록했다. 빌드할 때 다운로드하지 않는다.

- GLFW: https://github.com/glfw/glfw/releases/tag/3.5.1 — `glfw/LICENSE.md`.
- GLEW: https://github.com/nigels-com/glew/releases/tag/glew-2.3.1 — `glew/LICENSE.txt` 및 소스에 포함된 고지.
- 기존 cgltf는 변경하지 않는다.
- `WindowDependencies.vcxproj`는 Win32/x64 및 Debug/Release에 맞춰 두 라이브러리의 C 소스를 하나의 정적 라이브러리로 만든다. 게임 프로젝트 참조를 통해 링크한다. CMake 빌드는 별도의 정적 GLFW/GLEW 타깃을 사용한다.
- MSVC CRT도 `/MT` 또는 `/MTd`로 맞춘다. 배포된 게임은 GLFW/GLEW/Visual C++ 재배포 DLL을 별도 준비할 필요가 없다. Windows 시스템 DLL과 OpenGL 드라이버는 운영체제·GPU 설치에 따른다.
- 과거의 FreeGLUT/GLEW 사전 컴파일 파일은 이전 자료로 보존하지만 새 빌드에서는 참조하지 않는다. `Dependencies/glew.h`는 포함 경로 호환용 래퍼이며, 실제 헤더와 소스는 동일한 공식 GLEW 배포를 사용한다.
- 외부 소스는 프로젝트 `.clang-format`을 적용하지 않는다. 소스 변경이 필요하면 원본 수정 및 해시 변경을 명시적으로 기록한다.
