# 렌더링 최적화와 지속 프로파일링

## 적용 범위

- 첫 사냥터와 `--tutorial`에 공통 적용한다. 씬 그래프의 부모·자식 계층이나 공간 트리는 이번에 추가하지 않았다.
- Actor의 크기·회전·높이를 반영한 보수적 화면 경계 판정으로 화면 밖 몸체·그림자·장식·이름표 생성을 건너뛴다. HUD는 화면 좌표이므로 이 판정에서 제외한다.
- 모델·캐릭터는 스프라이트 아틀라스, 문자열은 별도의 텍스트 아틀라스를 공유한다. 이미지 가장자리에 여유 픽셀을 복제하여 인접 이미지가 선형 필터링으로 번지는 것을 방지한다.
- 렌더 큐는 원래 깊이/반투명 순서를 유지한다. 연속된 동일 아틀라스 페이지의 명령만 합친다. 단색 도형과 절차적 머터리얼은 텍스처 전환 없이 같은 배치에 들어간다.
- 동적 정점은 큐 제출마다 한 번 업로드한다. 이전 프레임 저장소를 분리하는 스트리밍 방식으로 GPU와의 버퍼 경합을 피한다.
- 지형 바닥은 정적 GPU 버퍼에 저장한다. 카메라 이동은 셰이더 오프셋만 변경하며, 맵/Actor 배치·변환·표시 또는 튜토리얼 숲 복구 상태가 바뀌면 재생성한다. 물 셰이더의 시간 애니메이션은 계속된다.
- 정적 지형은 연속 구간의 경계를 보관하고 화면에 걸치는 구간만 `glMultiDrawArrays`로 제출한다. 지형 위 풀·물거품 등 동적 장식은 Actor 단위로 화면 밖을 제외한다.
- 타원/그림자의 단위원 좌표를 캐싱하여 매 프레임 삼각함수를 다시 계산하지 않는다. Actor 렌더 콜백은 템플릿으로 받아 오브젝트별 `std::function` 할당을 피한다.
- 블룸 흐림 반복은 기본 3회에서 2회로 조정했다. 기본 후처리 draw는 8회에서 6회가 되며, 원래 반복 수로 되돌리거나 블룸만 꺼서 비교할 수 있다.

## 로그 위치와 기본 동작

실행 파일 옆 `performance-logs/profile-<UTC 시각>-<PID>-<밀리초>-<파트>.jsonl`에만 기록한다. CMD 콘솔에는 출력하지 않는다. 게임 UI의 한글은 유지하며 로그 필드만 분석용 영어 식별자를 사용한다.

매 프레임의 카운트 출력은 제거했다. 정상 실행에서는 약 1초마다 집계 한 줄을 기록하고 종료 시 남은 집계를 저장한다. 메모리 샘플은 윈도우마다 재사용한다. 한 세션의 파일은 약 16 MiB씩 4개를 순환해 약 64 MiB로 제한한다. 순환 시 해당 세션의 오래된 파트를 덮어쓰며, 다른 실행 세션의 로그는 삭제하지 않는다. 여러 번 실행한 로그 전체 용량은 사용자가 관리한다.

쓰기 권한 또는 디스크 문제로 파일 기록이 실패해도 콘솔로 우회 출력하지 않는다. 로깅 자체의 집계·직렬화·쓰기 비용도 `previous_log_write_ms`에 남긴다.

이벤트 종류:

- `profile_session`: 스키마 버전, 모드, Debug/Release 빌드, 계측 방식.
- `renderer_configuration`: GPU/드라이버 문자열, 내부 해상도, 블룸 설정, GPU 타임스탬프 지원 여부.
- `startup_cost`: 모델 캐시 로딩/생성·맵 초기화 등 시작 비용. 정상 프레임 집계와 분리한다.
- `performance_window`: FPS, 프레임 시간 분포, CPU/GPU 구간 비용, 카운터, 리소스 추정치와 가장 느렸던 프레임.

## 주요 필드 해석

| 필드 | 의미 |
| --- | --- |
| `fps`, `frame_ms.mean/p95/max` | 실제 프레임 종료 간격 기준. 업데이트·렌더링·프레젠트·이벤트 대기·로그 쓰기 등의 영향 포함. 첫 프레임만 선행 간격이 없어 자체 렌더 시간 사용 |
| `cpu_update`, `cpu_enemy_ai`, `cpu_navigation`, `cpu_collision_movement` | 게임 업데이트, 몬스터 AI, BFS 길찾기, 이동 충돌 처리의 CPU 시간 |
| `cpu_render`, `cpu_terrain`, `cpu_world`, `cpu_ui`, `cpu_depth_sort` | 렌더러 전체 CPU 작업과 주요 하위 구간 |
| `cpu_static_geometry`, `cpu_queue_submit`, `cpu_postprocess` | 지형 캐시/구간 판정, 버퍼 업로드·명령 제출, 후처리 명령 제출 비용 |
| `cpu_text_rasterize`, `cpu_text_layout`, `cpu_texture_upload` | GDI 문자열 이미지 생성, 줄바꿈 계산, 아틀라스 배치·이미지 업로드 CPU 비용 |
| `cpu_cache_io`, `cpu_model_generation`, `cpu_map_generation` | 디스크 모델 캐시 경로 전체, 캐시 미스 시 모델 생성, 맵 생성 비용 |
| `cpu_present` | `glutSwapBuffers` CPU 소요 시간. VSync/드라이버/GPU 대기가 포함될 수 있음 |
| `draw_calls` | 실제 `glDrawArrays`/`glMultiDrawArrays` API 호출 수. 빈 큐는 호출하지 않음 |
| `draw_subcommands` | 다중 그리기의 각 구간까지 포함한 논리 그리기 수. API 호출 감소와 실제 제출 작업 감소를 구분할 때 사용 |
| `world_draw_calls`, `post_draw_calls`, `ui_draw_calls` | 패스별 API 호출 수. 후처리 이후 그리는 월드 이름표도 UI 패스에 포함 |
| `queue_batches`, `texture_binds` | 동적 큐 배치 수와 실제 텍스처 바인딩 호출 수 |
| `uploaded_bytes`, `buffer_uploads`, `submitted_vertices` | 정점 업로드 바이트/횟수와 제출 정점 수. 정적 지형은 재생성할 때만 업로드 |
| `texture_upload_bytes`, `texture_uploads` | 아틀라스 이미지 내용 업로드 바이트/횟수. 페이지 빈 저장소 할당량과는 다름 |
| `actor_*_attempts` | Actor 렌더 시도/화면 밖 제외/숨김 횟수. 같은 Actor의 몸체와 그림자 등 여러 호출이 포함되므로 고유 개체 수가 아님 |
| `terrain_ranges_tested/culled` | 캐시 지형 구간 판정/제외 수 |
| `*_cache_hits/misses/resets`, `static_cache_rebuilds` | 모델·텍스트·디스크·지형 캐시의 효과와 재생성 여부 |
| `disk_cache_write_failures`, `atlas_allocation_failures` | 캐시 쓰기 실패와 아틀라스 입력 크기/지원 크기 검사 실패. 모든 드라이버 오류를 감시하는 지표는 아님 |
| `gpu.world_ms_mean/post_ms_mean/ui_ms_mean` | 비동기 타임스탬프 구간별 평균 경과 시간. 샘플이 없으면 `null`이며 0으로 해석하지 않음 |
| `gpu.samples/last_sample_frame/max_lag_frames` | GPU 측정 표본 수, 최근 결과의 프레임 ID, 결과 지연. CPU 집계와 정확히 같은 프레임 집합은 아님 |
| `gpu_query_pending/skipped` | 아직 준비되지 않은 결과와 빈 슬롯 부재/미지원으로 생략된 측정. 결과를 강제로 기다리지 않음 |
| `resources` | 소유 텍스처 저장소 추정 바이트, 정점 버퍼 용량, 문자열 캐시 개수. 프로세스 전체 RAM이나 실제 드라이버 VRAM 점유량은 아님 |
| `worst_interval_frame` | 해당 집계에서 가장 긴 간격을 보인 프레임의 ID, CPU 구간 시간과 draw call 수 |

CPU 구간 시간은 **inclusive**다. `cpu_render` 안에 `cpu_world`, 그 안에 정렬이나 문자열 생성이 들어갈 수 있으므로 전부 더하면 중복된다. GPU 타임스탬프도 GPU의 순수 연산 점유율이 아니라 두 명령 사이의 경과 시간이며, CPU 제출 지연으로 GPU가 쉬는 시간이 포함될 수 있다. p95는 해당 집계 표본의 정렬된 95% 위치 값이다.

## 비교 실행 설정

실행 전에 프로세스 환경 변수로 설정한다. Visual Studio의 디버깅 환경 변수에도 같은 이름을 사용할 수 있다.

- `ERMARIN_PROFILE=0`: CPU 카운터·타이머, GPU 타임스탬프, 프로파일 로그 비활성화. 최적화 자체는 유지한다.
- `ERMARIN_PROFILE_CONSOLE`: 제거됨. 값과 무관하게 콘솔 출력은 하지 않는다.
- `ERMARIN_BLOOM=0`: 블룸 추출/흐림 생략. 최종 합성과 톤 처리/HUD는 유지한다. 후처리 draw는 1회다.
- `ERMARIN_BLOOM_ITERATIONS=0..3`: 블룸 흐림 반복 수. 기본 2, 이전 품질 설정은 3. 0은 블룸 추출만 하고 흐림은 하지 않는다.

## 확인 절차와 AI에 전달할 내용

1. 동일한 빌드 구성·맵 시드·카메라 위치로 비교한다. 가능하면 Release와 Debug 결과를 분리한다.
2. 초기 모델/문자열 생성이 지난 뒤 정지·이동·전투·능력치 메뉴를 각각 수 초씩 확인한다.
3. 보통의 따뜻한 캐시 상태에서 draw call 감소, `static_cache_rebuilds`가 0인지, `uploaded_bytes`와 CPU/GPU 시간이 감소하는지 본다. 숫자는 실행 결과로 확인하며 목표 FPS 달성을 미리 단정하지 않는다.
4. 화면 가장자리, 확대/회전한 Actor, 건물 뒤 캐릭터, 한글 텍스트, 물/불꽃 애니메이션과 맵 재생성을 확인한다. 새 큰 오브젝트는 그림자·라벨까지 포함하도록 `SetRenderHalfExtent()`를 설정한다.
5. 장시간 숫자 변화로 텍스트 캐시가 재활용되어도 이미지가 사라지거나 이전 글자가 표시되지 않는지 확인한다.
6. 느린 상황의 `performance_window` 앞뒤 여러 줄과 세션/렌더러 설정을 AI에 전달한다. 창 전환·일시정지·디버거 정지 여부도 알려준다. 긴 이벤트 대기는 CPU/GPU가 낮아도 `frame_ms`를 크게 만들 수 있다.

분석 힌트: draw call은 줄었는데 `cpu_ui`/텍스트 미스가 높으면 UI 생성 경로, `cpu_navigation`이 높으면 길찾기, GPU 후처리 시간이 높으면 블룸 설정, `cpu_present`만 높으면 프레젠트/동기화 조건부터 확인한다. 로그 하나만으로 병목을 확정하지 않는다.

## 향후 계측 추가 규칙

새 시스템에는 `PerfStage`와 같은 순서의 `StageNames` 항목을 추가하고 `ProfileScope`로 구간을 감싼다. 수량은 `PerfCounter`/`CounterNames`와 `Count()`를 사용한다. 이름 개수는 컴파일 시 검사한다. 이름은 객체 주소·프레임별 문자열 대신 고정된 영문 `snake_case`를 사용한다.

현재 계측기는 메인 스레드용이다. 비동기 로딩/멀티스레드 도입 시 스레드별 수집 후 병합하도록 확장해야 한다. 드라이버 내부 병목, 개별 셰이더 명령, OS 스케줄링, 전체 메모리 할당은 자동으로 모두 측정되지 않는다. 이 문서의 주요 경로와 확장 지점을 제공하는 범위다.

빌드·실행·실제 FPS 및 GPU 출력 검증은 사용자 확인 대상으로 남긴다.

## 다섯 마을 확장 계측

`navigation_requests`는 A* 요청 수, `navigation_expanded_nodes`는 실제 확장 노드 수, `resident_decisions`는 저빈도 갱신에서 확인한 주민 슬롯 수, `news_deliveries`는 다른 마을에 처음 전달된 소식 수다. `world_population_initialized` 이벤트에 지도 크기·마을 수·NPC 수·몬스터 슬롯·시드를 기록한다. `village_news_delivery` 이벤트에는 소식 ID·발생 마을·도착 마을·운반 NPC·월드 시각을 기록한다.

인구 확대 후 `cpu_npc_simulation`, `cpu_navigation`, `cpu_terrain`, `cpu_ui`, 몬스터 AI와 위 카운터를 함께 비교한다. 경로 계획은 판단 갱신당 최대 4건이며, 정적 지형 VBO는 유지하고 매 프레임 효과 처리와 미니맵 표본을 제한한다. 이 변경의 실제 FPS·부팅 시간·메모리 비용은 아직 측정하지 않았다. 상세 설계와 사용자 실행 확인 항목은 WORLD_EXPANSION.md를 참고한다.
