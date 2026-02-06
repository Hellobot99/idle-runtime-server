# 게임 서버 아키텍처

### 1단계: 진입점 & 설정
| 순서 | 파일 | 핵심 포인트 |
|------|------|------------|
| 1 | `src/main.cpp` | 서버 시작 순서, TTY 감지 |
| 2 | `src/Config/ConfigManager.cpp` | config.ini 파싱 |

### 2단계: 네트워크 계층
| 순서 | 파일 | 핵심 포인트 |
|------|------|------------|
| 3 | `src/Network/Server.h/cpp` | Boost ASIO, Accept 루프, IO 스레드 풀 |
| 4 | `src/Network/ClientSession.h/cpp` | 비동기 읽기/쓰기, 패킷 파싱 |
| 5 | `src/Network/PacketHandler.cpp` | 패킷 분배 (switch-case), Protobuf 역직렬화 |
| 6 | `src/Network/Command.h/cpp` | Command 패턴, 40+ 커맨드 클래스 |

### 3단계: 게임 로직 계층
| 순서 | 파일 | 핵심 포인트 |
|------|------|------------|
| 7 | `src/Game/GameLogic.h/cpp` | 메인 게임 루프, Command 큐 처리 |
| 8 | `src/Game/Object/User.h/cpp` | 플레이어 객체, 상태 저장 |
| 9 | `src/Game/Object/UserManager.h/cpp` | 플레이어 맵 관리 |
| 10 | `src/Game/Systems/EconomySystem.cpp` | 크레딧 자동 지급 (대표 시스템) |

### 4단계: 데이터 저장 계층
| 순서 | 파일 | 핵심 포인트 |
|------|------|------------|
| 11 | `src/Persistence/PersistenceManager.cpp` | MySQL + Redis 통합, 워커 스레드 풀 |
| 12 | `src/Persistence/DBConnectionPool.cpp` | MySQL 연결 풀 |
| 13 | `src/Persistence/RedisClient.cpp` | Redis 명령 실행 |
| 14 | `src/Persistence/DataAccess/UserDAO.cpp` | SQL 쿼리 실행 |

---

## 폴더 구조

```
src/
├── main.cpp                    # 서버 진입점
├── Config/                     # 설정 관리
├── Network/                    # 네트워크 (TCP, 패킷 처리)
│   ├── Server.cpp              # 메인 서버 (Boost ASIO)
│   ├── ClientSession.cpp       # 클라이언트 세션
│   ├── PacketHandler.cpp       # 패킷 분배
│   └── Command.cpp             # Command 패턴
├── Game/                       # 게임 로직
│   ├── GameLogic.cpp           # 게임 루프
│   ├── DataManager.cpp         # CSV 데이터 로드
│   ├── Object/                 # 게임 객체 (User, Room, Crew)
│   └── Systems/                # 게임 시스템 10개
├── Persistence/                # 데이터 저장
│   ├── PersistenceManager.cpp  # DB + Redis 통합
│   ├── DBConnectionPool.cpp    # MySQL 풀
│   ├── RedisClient.cpp         # Redis 클라이언트
│   └── DataAccess/             # DAO (SQL 쿼리)
├── Logging/                    # 로깅
├── Utils/                      # 유틸리티
└── Gen/                        # Protobuf 생성 코드
```

---

## 스레드 구조

```
┌─────────────────────────────────────────────────────────────┐
│                        Main Thread                          │
│  - 서버 초기화                                               │
│  - 콘솔 명령 또는 시그널 대기 (isatty 분기)                    │
└─────────────────────────────────────────────────────────────┘
        │
        ▼
┌─────────────────────────────────────────────────────────────┐
│                    IO Thread Pool (N개)                     │
│  - TCP Accept                                               │
│  - 패킷 수신/송신 (async_read, async_write)                  │
│  - PacketHandler 호출                                       │
└─────────────────────────────────────────────────────────────┘
        │ Command Queue (ThreadSafe)
        ▼
┌─────────────────────────────────────────────────────────────┐
│                   GameLogic Thread (1개)                    │
│  - Command 큐에서 Pop → Execute                             │
│  - 시스템 Update (EconomySystem, WorldEventSystem 등)        │
│  - 동기 처리 (race condition 없음)                           │
└─────────────────────────────────────────────────────────────┘
        │ Task Queue (ThreadSafe)
        ▼
┌─────────────────────────────────────────────────────────────┐
│                  DB Worker Pool (N개)                       │
│  - MySQL 쿼리 실행                                          │
│  - Redis 캐시 업데이트                                       │
│  - 콜백으로 결과 전달                                        │
└─────────────────────────────────────────────────────────────┘
```

---

## 요청-응답 흐름

```
클라이언트                     서버
    │                          │
    │──── TCP 패킷 전송 ──────>│ IO Thread: ClientSession::ReadHeader/Body
    │                          │            PacketHandler::HandleXxx()
    │                          │            Command 생성 → Queue.Push()
    │                          │
    │                          │ GameLogic Thread: Queue.Pop()
    │                          │                   Command::Execute()
    │                          │                   User 상태 변경
    │                          │                   응답 패킷 생성
    │                          │
    │<─── TCP 응답 수신 ───────│ IO Thread: async_write()
    │                          │
```

---

## 데이터 저장 흐름 (Write-Through 캐싱)

```
GameLogic에서 데이터 변경
        │
        ▼
PersistenceManager::SaveXxx()
        │
        ├──> Redis에 즉시 저장 (HSET)
        │
        └──> TaskQueue에 DB 작업 추가
                    │
                    ▼ (워커 스레드)
             UserDAO::SaveXxx()
                    │
                    ▼
             MySQL UPDATE 실행
```

---

## 핵심 설계 패턴

| 패턴 | 사용처 | 목적 |
|------|--------|------|
| **Command** | Network → GameLogic | 요청을 객체화해서 큐에 저장 후 순차 실행 |
| **Producer-Consumer** | ThreadSafeQueue | 멀티스레드 안전한 작업 전달 |
| **Thread Pool** | IO, DB Worker | 스레드 재사용으로 효율 향상 |
| **Singleton** | PersistenceManager, ConfigManager | 전역 유일 인스턴스 |
| **Write-Through Cache** | Redis + MySQL | 캐시와 DB 일관성 보장 |

---

## 게임 시스템 목록

| 시스템 | 역할 |
|--------|------|
| EconomySystem | 크레딧/인컴 자동 지급 |
| GrowthSystem | 하드웨어 업그레이드 (CPU, RAM, Network) |
| LevelSystem | 레벨/경험치 |
| MegaCorpSystem | 보스전 (스테이지) |
| InfamySystem | 악명/신분 세탁 |
| DailyDungeonSystem | 일일 던전 |
| SocialSystem | 친구/팔로우 |
| WorldEventSystem | 월드 이벤트 |
| AchievementSystem | 업적 |
| LeaderboardManager | 리더보드 (Redis Sorted Set) |
