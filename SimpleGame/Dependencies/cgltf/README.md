# cgltf — 3D 시험용 GLB 파서

- 원본: https://github.com/jkuhlmann/cgltf/tree/v1.15
- 고정 버전: v1.15
- 헤더: https://raw.githubusercontent.com/jkuhlmann/cgltf/v1.15/cgltf.h
- 라이선스: MIT. 저작권·전체 라이선스 문구는 cgltf.h 끝에 보존했다.
- 포함된 헤더의 LF 기준 SHA-256: `E378A21C084BF1F288BB799DE827BB26906EFB024255F1ECF1705EA13F11C6EC`

외부 패키지 설치와 런타임 네트워크 접근이 없는 단일 헤더 의존성이다. `Test3DAsset.cpp` 한 곳에서만 `CGLTF_IMPLEMENTATION`을 정의한다. 이 파일은 외부 원본이므로 프로젝트 clang-format을 적용하지 않는다. parser는 cgltf를 사용하고, 노드 계층·샘플링·스키닝과 OpenGL 리소스 관리는 시험 모드 코드에서 담당한다. 이 의존성을 추가한 것으로 전체 glTF 확장·텍스처·머티리얼 지원을 제공하는 것은 아니다.
