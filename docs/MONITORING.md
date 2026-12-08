# 로컬 월드 모니터

## 자동 실행(2026-12-07)

새로 시작이나 이어하기로 **메인 게임에 들어가면** 게임이 실행 파일 옆 `monitoring/serve.py`를 `--open`으로 띄우고, 기본 웹브라우저에서 `http://127.0.0.1:8765`를 연다. 한 번 실행에 한 번만 연다. 시작 화면이나 오프닝 영상 중에는 열지 않는다.

- Python 실행기는 `py -3`, 없으면 `python`을 쓴다. Python이 없으면 조용히 건너뛴다.
- 서버는 창 없이 뜨고, 게임 프로세스의 작업 개체(job object)에 묶여 **게임을 끄면 함께 꺼진다**.
- 이미 다른 모니터 서버가 8765 포트를 쓰고 있으면 새로 띄우지 않고 브라우저만 연다.
- `--test` 실행에서는 열지 않는다.

## 게임 상태에 맞춘 변경(2026-12-07)

- `simulation_status`에 `opening`(오프닝 영상), `cutscene`(컷신), `menu`(인벤토리·능력치 화면)를 더했다.
- `player`: 레벨·경험치, 체력, 공격·방어, 미배분 점수, 금화·물약·약초, 처치 수, 가방 사용 칸, 장착 무기·갑옷, 지역과 위치.
- `quests`: 게임 화면의 퀘스트 추적과 같은 목록(제목, 목표, `active`·`turn_in`·`done`·`failed`)과 성장 목표.
- `mobs_by_kind`: 슬라임, 그림자 짐승, 큰 그림자별 전체·생존 수.
- 웹 화면에 플레이어 카드, 진행 중인 일, 적 종류별 생존 카드를 더했다.
- 게임에 없는 지역 이름 `REGION_CAMP`(야영지)를 화면에서 뺐고, `REGION_STARWOOD`는 게임 표기와 같은 "마을 사이 숲길"로 바꿨다.

## 실행

Python 3가 필요하다. 외부 패키지 설치는 없다. 게임을 직접 빌드한 다음 실행하고, 프로젝트 루트에서 아래 명령으로 읽기 전용 서버를 실행한다.

```powershell
py -3 monitoring/serve.py
```

브라우저에서 `http://127.0.0.1:8765`를 연다. 서버는 요청 로그를 CMD에 출력하지 않는다. 종료는 Ctrl+C다. HTML 파일을 직접 더블클릭하지 말고 이 URL로 접속한다.

기본 JSON 경로는 `x64/Debug/monitoring/world-state.json`이다. 다른 구성/폴더라면 **실제 실행 파일 옆** JSON을 지정한다.

```powershell
py -3 monitoring/serve.py --snapshot "C:/GitGit/gamesogong/x64/Release/monitoring/world-state.json" --port 8765
```

게임은 시작 화면·일시정지·포커스 해제·최소화 중에도 1초 간격으로 상태를 발행한다. 다른 창을 클릭하거나 게임을 최소화해도 시뮬레이션은 계속된다(최소화 중에는 화면만 그리지 않는다). 멈추는 것은 게임의 Esc 일시정지뿐이다. 포커스 여부는 `window_focused`로 따로 보내며, 화면은 상태 옆에 "(게임 창 비활성)"으로 표시한다. 정상 종료는 종료 상태를 발행하며, 비정상 종료·발행 실패는 5초 이후 수신 지연으로 표시된다. 마지막 표가 남더라도 현재 실시간 상태로 오인하지 않도록 경고한다.

## 데이터 경로

`FirstLevel::MonitoringSnapshot` → `WorldMonitor` → 실행 파일 옆 JSON 원자적 교체 → Python 루프백 HTTP 어댑터 → HTML `fetch` → JSON 파싱 → 표시.

게임 스레드에서 1초에 한 번 완결된 스냅샷을 만든다. 별도 스레드가 게임 객체를 읽지 않아 시뮬레이션 데이터 경쟁을 피한다. 임시 파일을 닫은 후 교체해 부분 JSON 노출을 피한다. 저장 실패 시 기존 완결 스냅샷을 유지하고 다음 주기에 다시 시도한다. 이 파일은 세이브 파일이 아니며 게임은 이를 읽어 상태를 복원하지 않는다.

HTTP는 `127.0.0.1`에만 바인딩한다. GET `/`와 `/api/snapshot`만 제공하고 디렉터리 탐색·게임 제어·외부 리소스·CORS는 제공하지 않는다. 로컬 PC의 다른 프로세스는 읽을 수 있으며 인증된 원격 관제 서버는 아니다. POST 메시지 수집 서버는 현재 범위가 아니다. JSON 수신 주체는 HTML이고 HTTP 조회 방식이다.

## 메시지 계약 v1

최상위 필드:

- `schema_version: 1`, `message_type: "world_snapshot"`
- `source_id`, `session_id`, `sequence`, `published_at_unix_ms`, `running`
- `worlds`: 월드 배열. 현재 WORLD_ERMARIN 하나를 발행한다.

각 월드:

- `world_id`, `name`, `simulation_status`, `world_day`, `world_seconds`, `time_segment`, `player_region_id`
- `counts`: `npc_total`, `npc_alive`, `npc_dead`, `mob_total`, `mob_alive`, `mob_respawning`
- `villages`: `village_id`, 이름, 안전, 식량, 의약, 긴장, 사기, 주변 숲 오염, 축제·채집길 상태
- `npcs`: `npc_id`, 이름, 직업, `home_village_id`, `region_id`, `alive`, `active`, 체력, 자산, 물품, 깨달음, 약탈 지수, 친화, 신뢰, 공포, 원한, 활동, 좌표
- `events`: `event_id`, `state`

NPC 수는 자율 시뮬레이션 `residents`와 기존 고정 회복용 야영지 관리인 Actor를 합친 값이다. 현재 초기 총 100명(마을당 20명)이며 플레이어는 제외한다. 고정 관리인은 별도 ID `NPC_CAMP_KEEPER`로 표시하며 없는 체력·경제·관계 수치는 null(해당 없음)로 보낸다. 죽은 NPC도 등록 수에 포함하며 별도 생존/사망 수를 표시한다. 몹 전체 수는 현재 `enemies` 슬롯 수(초기 100개)이며 죽어 재등장 대기 중인 슬롯을 포함한다. 자율 NPC와 몹의 생존은 health>0, 고정 관리인은 Actor 파괴 여부 기준이므로 화면 밖 개체도 센다. 마을 집계는 소속 기준과 실제 체류 인원을 따로 표시한다. 실제 마을 5개를 발행하며 야영지/숲을 가짜 마을로 집계하지 않는다.

확장 JSON은 기존 schema_version 1에 필드를 추가한다. `map`에 맵 크기·인접 교역로 거리·기본 이동 시간을 보낸다. 각 마을에 `mood`, `residents_alive`, `present_npcs`, `traveling_couriers`, `news_known_count`, `last_news_arrival_seconds`, `last_carrier_npc_id`, `centre`, `known_news`를 추가한다. 소식 목록은 해당 마을이 아는 최근 6건이며 발생 마을·시각·종류·본문을 포함한다. NPC는 `known_news_count`, `courier`, `destination_village_id`를 추가로 제공한다. 관제 화면은 플레이어 지식과 별개의 전체 개발용 상태이며 소식 전달 여부는 마을별 보유 목록으로 확인한다. 상세 규칙은 WORLD_EXPANSION.md를 참고한다.

## 향후 통합 경계

스테이지 번호나 C++ 객체 포인터를 식별자로 쓰지 않는다. 주민은 문서의 NPC ID를 사용한다. 서로 다른 발행기의 엔티티 식별 키는 `(source_id, world_id, npc_id)`로 해석한다. `villages`와 `worlds`는 배열이며 HTML은 수신 데이터에서 월드 선택·마을 카드를 구성한다.

월드간 이동이나 최종 서버 구조는 이번에 결정/구현하지 않는다. 향후 HTTP push, WebSocket, 통합 서버를 선택하면 발행/수신 어댑터를 교체하고 동일 상태 계약을 유지할 수 있다. 이동 시 동일 인물의 npc_id를 유지하고 world_id/region_id/home_village_id의 의미를 명시한다. 여러 프로세스 병합, 중복 제거, 권위 서버 선정, 전송 재시도 큐는 후속 통합 작업이다. 현재 여러 게임 프로세스를 같은 실행 폴더에서 띄우면 같은 파일을 덮어쓰므로 한 번에 하나만 실행한다.

## 기존 로그

CMD의 draw call·프로파일·월드 사건 출력과 렌더러 출력은 제거했다. 성능 JSONL 파일은 유지하며 `cpu_monitoring_publish`로 스냅샷 생성·파일 발행 비용을 측정한다. 셰이더 오류는 OutputDebugString을 통해 Visual Studio 출력 창에서 확인한다. 콘솔 창 자체를 숨기거나 실행 파일의 subsystem을 변경하지는 않았다.

## 사용자 검증

1. 빌드 후 게임 실행. 실행 파일 옆 monitoring/world-state.json 생성 확인.
2. 서버 시작 후 URL 접속. NPC 표·마을 카드·개체 수 확인.
3. 사냥 전후 mob_alive/mob_respawning 변화, 주민 부상·금화·관계 변화 확인.
4. 다른 창 클릭·최소화 중에도 시간과 주민이 계속 움직이는지, Esc 일시정지·정상 종료 시 표시 확인.
5. 서버 중단 또는 잘못된 --snapshot 경로에서 오류 안내와 마지막 데이터 표시 확인.
6. CMD에 반복 로그가 없는지 확인. 성능 파일 로그와 HTML 수신은 별개다.

이번 작업에서는 게임 빌드·실행 및 브라우저 실행 검증을 하지 않았다.
