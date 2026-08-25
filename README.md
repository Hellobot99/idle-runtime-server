# Idle-Runtime Server

boost.asio 기반 방치형(Idle) 멀티플레이 게임 서버입니다. 2인 팀 프로젝트로 진행한
[Project-Idle-Runtime](https://github.com/project-idle-runtime/Project-Idle-Runtime)의
**서버 부분만 떼어낸 레포**입니다 — 본인이 기획+서버를, 팀원이 Unity 클라이언트를
담당했습니다.

## 기술 스택
- C++, boost.asio (네트워크)
- Protocol Buffers (패킷 직렬화)
- MySQL (영속 데이터), Redis (캐시, 리더보드용 Sorted Set)
- Docker / Docker Compose (배포)
- GitHub Actions (서버 빌드 CI)

## 스레드 구조 — Command 패턴으로 게임 로직을 한 스레드에 몰아넣기
```
IO 스레드 풀(N개)  →  Command 큐(ThreadSafe)  →  GameLogic 스레드(1개)  →  Task 큐  →  DB 워커 풀(N개)
 accept/read/write     요청을 Command 객체로       Command 순차 실행         MySQL/Redis 처리
                        만들어 큐에 적재             (User 상태 변경 등)
```
네트워크 I/O는 여러 스레드가 처리하지만, 실제 게임 상태를 바꾸는 로직(Command::Execute)은
**전부 GameLogic 스레드 하나에서 순차 실행**한다. 여러 스레드가 유저 상태를 동시에
건드릴 일이 아예 없어서 락 없이도 레이스 컨디션을 원천 차단하는 구조 — C++
IOCP/csharp-zone-mmo-server 프로젝트가 세션별/존별 뮤텍스로 동시성을 제어하는 것과는
다른 접근이다. DB 저장은 Redis에 즉시 쓰고 MySQL은 워커 스레드가 비동기로 따라가는
Write-Through 캐싱 구조.

아키텍처 전체(요청-응답 흐름, 폴더 구조, 설계 패턴 표 등)는
[`Server/docs/architecture.md`](Server/docs/architecture.md)에 더 자세히 정리돼 있다.

## 게임 시스템
방치형 게임 특유의 시스템을 서버 권위(server-authoritative)로 구현했다.

| 시스템 | 역할 |
|---|---|
| EconomySystem | 크레딧/인컴 자동 지급 |
| GrowthSystem | 하드웨어(CPU/RAM/Network) 업그레이드 |
| LevelSystem | 레벨/경험치 |
| MegaCorpSystem | 보스전(스테이지) |
| InfamySystem | 악명/신분 세탁 |
| DailyDungeonSystem | 일일 던전 |
| SocialSystem | 친구/팔로우 |
| WorldEventSystem | 월드 이벤트 |
| AchievementSystem | 업적 |
| LeaderboardManager | 리더보드 (Redis Sorted Set) |

## 구성
```
Server/
 ├─ src/Network      Server, ClientSession, PacketHandler, Command (40+ 커맨드 클래스)
 ├─ src/Game         GameLogic, DataManager, Object(User 등), Systems(위 10개)
 ├─ src/Persistence  DBConnectionPool(MySQL), RedisClient, PersistenceManager, DAO
 ├─ src/Auth         GoogleAuthHelper (구글 OAuth 로그인)
 ├─ src/Logging      LogManager
 ├─ docs/            architecture.md, optimization/(부하테스트 최적화 기록)
 └─ LoadTest/        부하테스트 도구 (아래 참고)
Common/Proto/         서버·클라 공용 패킷 정의(.proto)
```

## 1. 필수 준비 사항

- Docker Desktop
- VS Code (Dev Containers 확장 프로그램)

## 2. 프로젝트 설치

```bash
git clone git@github.com:Hellobot99/idle-runtime-server.git
```

## 3. 서버 실행

1. VS Code로 이 프로젝트의 `Server` 폴더를 엽니다.
2. 왼쪽 아래의 >< (녹색 아이콘) 을 클릭하거나 F1 키를 눌러 `Dev Containers: Reopen in Container` 를 선택합니다. 초기 실행 시 도커 이미지를 다운로드하느라 시간이 조금 걸릴 수 있습니다.
3. VS Code 터미널이 `vscode@...` (리눅스 환경)으로 바뀌었는지 확인합니다.
4. 아래 명령어로 서버를 빌드하고 실행합니다.

```bash
cd ..
./run_server.sh
```

```bash
# run_server.sh 권한이 없다고 뜰 시
chmod +x run_server.sh
```

- 서버가 정상 실행되면 `Game Server is running...` 로그가 출력됩니다.

## Protobuf 패킷 수정이 필요할 시

1. `Common/Proto/Protocol.proto` 파일을 수정합니다.
2. VS Code(Dev Container) 터미널에서 다음 명령어를 입력합니다.

```bash
make proto
```

## 부하테스트 도구
`Server/LoadTest`에 C# 기반 부하테스트 클라이언트가 있다. 램프업(점진적 접속),
5초마다 실시간 통계 출력, 종료 시 최종 리포트를 지원하고, 시나리오를 나눠서
접속 패턴 자체를 다르게 시뮬레이션한다.

| 시나리오 | 내용 |
|---|---|
| `normal` (기본) | 일반적인 플레이 패턴 |
| `login-storm` | 짧은 시간에 로그인이 몰리는 상황 (오픈/이벤트 직후 가정) |
| `social` | 친구/소셜 기능 위주 트래픽 |

```bash
cd Server/LoadTest
dotnet run -- --host <서버IP> --port 7777 --clients 100 --ramp-up 10 --duration 60 --scenario normal
```
AWS EC2 t3.small에 실제로 배포해서 4000 CCU까지 돌렸다. 로그인 폭주 시나리오에서
DB 풀 튜닝, 캐싱(L1/Redis), 스레드 튜닝을 거쳐 12단계로 최적화한 과정(Login 평균
3,931ms → 605ms, **-85%**)과, 일반 플레이 시나리오에서 IOCP 프로젝트와 동일한
Nagle/TCP_NODELAY 버그를 발견해 고친 기록(특정 액션 -83%)을 [LOADTEST.md](LOADTEST.md)에
정리했다.

## 참고
- Unity 클라이언트를 포함한 원본 팀 프로젝트는
  [project-idle-runtime/Project-Idle-Runtime](https://github.com/project-idle-runtime/Project-Idle-Runtime)에
  있습니다 (팀원 소유 자산이 섞여 있어 비공개일 수 있음).
