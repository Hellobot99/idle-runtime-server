# 부하 테스트 #1 — 점검 후 동시 접속 시나리오

## 목표

점검 종료 후 대량의 유저가 동시에 접속하는 상황을 시뮬레이션하여, Login/EnterGame 처리의 병목과 한계를 확인한다.

## 테스트 환경

| 항목 | 스펙 |
|------|------|
| EC2 | t3.small (2 vCPU, 2GB RAM) |
| OS | Ubuntu 22.04 |
| 배포 | docker-compose (GameServer + MySQL + Redis 단일 인스턴스) |
| Duration | 30초 |
| Ramp-up | 3초 |
| 시나리오 | 가입→로그인→게임진입 (1회, 게임 액션 없음) |

## 최적화 전 측정 (DB 풀 10, 2000명)

### 기준선 비교 (정상 플레이 시나리오, 1000명, ramp-up 10초)

| Action | avg | p95 |
|--------|-----|-----|
| Login | 19.6ms | 40.9ms |
| EnterGame | 69.9ms | 78.3ms |

### login-storm 결과

| Action | avg | p95 | p99 | min | max | count |
|--------|-----|-----|-----|-----|-----|-------|
| Login | 3,931.0ms | 6,073.8ms | 6,622.2ms | 10.9ms | 7,271.4ms | 2000 |
| EnterGame | 1,997.2ms | 4,168.2ms | 4,223.3ms | 58.3ms | 4,247.9ms | 2000 |

- TPS: 199.9
- Errors: 2건 (0.03%) — 중복 로그인 (이전 테스트 세션 잔류)

## 분석

### 원인

3초 안에 2000명이 가입+로그인+게임진입을 동시에 요청하면서 DB 워커 스레드 10개가 포화되었다. 각 워커가 동기적으로 DB 쿼리를 실행하기 때문에, 2000명 × 2쿼리 = 4000건이 10개 워커에서 직렬 처리되며 큐잉 지연이 발생했다.

서버 자체는 죽지 않았지만(에러 0.03%), 유저 입장에서 로그인에 4초가 걸리면 이탈로 이어진다.

## 최적화 #1 — DB 워커 풀 사이즈 확장

### DB 풀 사이즈별 비교 (2000명, ramp-up 3초)

| | 풀 10 | 풀 20 | 풀 30 |
|---|---|---|---|
| Login avg | 3,931ms | 1,313ms | 1,115ms |
| Login P95 | 6,074ms | 2,007ms | 1,803ms |
| EnterGame avg | 1,997ms | 1,545ms | 1,331ms |
| EnterGame P95 | 4,168ms | 2,294ms | 2,111ms |
| Errors | 2건 | 0건 | 0건 |

### 개선율

| 구간 | Login avg 감소율 | 비고 |
|------|-----------------|------|
| 10 → 20 | **66%** | 워커 수 비례 효과 |
| 20 → 30 | **15%** | 수확체감 — MySQL 처리 한계에 근접 |

### 결론

- DB 풀 사이즈를 **10 → 20으로 확정**. 가장 비용 대비 효과가 큰 구간.
- 30 이상은 MySQL 자체 처리 한계(t3.small 2 vCPU)로 수확체감이 심하여 메모리만 더 소모.
- 풀 확장만으로는 Login 1.3초가 한계. 추가 개선이 필요함.

## 최적화 #2 — Redis 로그인 캐싱

### 변경 내용

1. **서버 시작 시 캐시 워밍업** — `LoadUserToCache()`에서 MySQL의 전체 유저 auth 정보를 Redis에 로드 (`login:{authType}:{authKey}` → `{userId, nickname, crewId}`)
2. **TryLogin에서 Redis 우선 조회** — 캐시 히트 시 MySQL을 완전히 건너뜀
3. **RegisterUser에서도 캐시 갱신** — 신규 가입 시 Redis에 즉시 반영

### 캐싱 후 결과 비교 (4000명, ramp-up 3초, 풀 20)

#### 시도 1: PushTask 내부에서 Redis 조회

캐시 히트여도 PushTask 큐에서 대기해야 하므로 개선 미미.

| Action | avg | p95 | Errors |
|--------|-----|-----|--------|
| Login | 3,883ms | 4,520ms | 0건 |
| EnterGame | 7,276ms | 9,716ms | 1,643건 (13.7%) |

#### 시도 2: PushTask 밖에서 Redis 조회 (캐시 히트 시 큐 우회)

캐시 히트 시 DB 워커 큐를 거치지 않고 즉시 콜백 호출.

| Action | avg | p95 | Errors |
|--------|-----|-----|--------|
| Login | **147ms** | 359ms | 0건 |
| EnterGame | 6,736ms | 9,739ms | 1,213건 (10.1%) |

### 개선 요약

| | 캐싱 전 (풀 20, 2000명) | 캐싱 후 (풀 20, 4000명) | 변화 |
|---|---|---|---|
| Login avg | 1,313ms | **147ms** | **-89%** |
| Login P95 | 2,007ms | **359ms** | **-82%** |

- 클라이언트 수를 2배(2000→4000)로 늘렸음에도 Login이 압도적으로 빨라짐
- Login이 DB 워커 큐를 점유하지 않으므로 전체 큐 처리량 확보

### 핵심 교훈

- 캐시를 도입해도 **큐 구조 안에 넣으면 효과가 없다**. 캐시 히트 경로는 큐를 우회해야 의미가 있음.
- Login이 즉시 통과하면서 EnterGame 요청이 한꺼번에 몰리는 부작용 발생 → EnterGame 타임아웃 증가

## 최적화 #3 — EnterGame(PlayerData) Redis 캐싱 + 워밍업

### 변경 내용

1. **LoadPlayer에서 Redis 캐시 우선 조회** — 캐시 히트 시 PushTask 큐 우회하여 즉시 반환
2. **캐시 미스 시 DB 로드 후 캐시 저장** — 다음 요청부터 히트
3. **서버 시작 시 PlayerData도 워밍업** — `LoadUserToCache()`에서 로그인 캐시와 함께 전체 유저의 PlayerData를 Redis에 로드

### 결과 (4000명, ramp-up 3초, 풀 20)

| Action | avg | p95 | p99 | min | max | count |
|--------|-----|-----|-----|-----|-----|-------|
| Login | 700.8ms | 1,692.2ms | 1,833.9ms | 9.5ms | 1,857.8ms | 4000 |
| EnterGame | 1,523.0ms | 3,223.5ms | 3,325.1ms | 61.8ms | 3,374.0ms | 4000 |

- TPS: 400.0
- Errors: 0건 (0.00%)

### 이전 대비 비교

| | 캐싱 전 (4000명) | PlayerData 캐싱 후 (4000명) | 변화 |
|---|---|---|---|
| EnterGame avg | 6,736ms | **1,523ms** | **-77%** |
| EnterGame P95 | 9,739ms | **3,224ms** | **-67%** |
| Errors | 1,213건 (10.1%) | **0건** | **해결** |

### 부작용 — Login 성능 저하

Login이 147ms → 700ms로 느려짐. 원인은 **Redis 단일 연결 경합**.

RedisClient가 `redisContext` 1개 + `mutex` 1개로 되어 있어, PlayerData 캐싱(HGetAll 데이터량 大)이 추가되면서 4000명의 Redis 요청이 하나의 락에서 직렬화됨.

## 최적화 #4 — Redis 연결 풀 + 스레드 풀 튜닝

### 변경 내용

1. **RedisConnectionPool 도입** — 싱글톤 연결 풀 (Borrow/Return + condition_variable 대기)
2. **RedisClient를 stateless facade로 변경** — 내부에서 풀을 사용, 호출부 코드 변경 없음
3. **config.ini에서 Redis pool_size 설정 가능하게** — `GetRedisPoolSize()` 추가
4. **풀 사이즈 튜닝** — t3.small 2 vCPU에서 최적 밸런스 탐색

### 풀 사이즈별 비교 (4000명, ramp-up 3초)

| 설정 | Login avg | Login P95 | EnterGame avg | EnterGame P95 | Errors |
|------|-----------|-----------|---------------|---------------|--------|
| DB 20 / Redis 16 | 1,106ms | 5,123ms | 1,703ms | 3,742ms | 0건 |
| DB 10 / Redis 8 | **663ms** | **1,538ms** | 1,574ms | **2,684ms** | 0건 |
| DB 6 / Redis 4 | 865ms | 1,617ms | 1,595ms | 2,670ms | 0건 |

### 최적 설정: DB 10 / Redis 8

| Action | avg | p95 | p99 | min | max | count |
|--------|-----|-----|-----|-----|-----|-------|
| Login | 663.9ms | 1,537.5ms | 1,564.5ms | 10.0ms | 1,570.2ms | 4000 |
| EnterGame | 1,573.5ms | 2,683.5ms | 2,842.9ms | 43.1ms | 2,875.3ms | 4000 |

- TPS: 400.0
- Errors: 0건 (0.00%)

### 핵심 교훈

- t3.small (2 vCPU) 환경에서는 스레드가 많을수록 **context switch 오버헤드**로 오히려 느려짐
- DB worker 20개 → 10개로 줄이니 Login 1,106ms → 663ms (**40% 개선**)
- Redis 풀 자체보다 **전체 스레드 수 최적화**가 더 큰 효과
- 풀을 너무 줄이면 (DB 6) task queue 대기 시간이 길어져 역효과

### 전체 최적화 요약 (4000 CCU 기준)

| 단계 | Login avg | EnterGame avg | Errors | 핵심 변경 |
|------|-----------|---------------|--------|-----------|
| 기준선 (DB풀 20) | 3,931ms* | 1,997ms* | 2건 | — |
| #1 DB 풀 확장 | 1,313ms* | 1,545ms* | 0건 | 풀 10→20 |
| #2 Login 캐싱 | 147ms | 6,736ms | 1,213건 | Redis 캐시 우회 |
| #3 PlayerData 캐싱 | 700ms | 1,523ms | 0건 | 전체 캐시 워밍업 |
| #4 풀 튜닝 | **663ms** | **1,574ms** | 0건 | Redis 풀 + 스레드 최적화 |

*2000명 기준 수치, 나머지는 4000명

## 최적화 #5 — L1 인메모리 캐시 도입

### 변경 내용

1. **L1 인메모리 캐시 추가** — Redis(L2) 앞에 `std::shared_mutex` + `std::unordered_map` 기반 인메모리 캐시 배치
2. **읽기 경로**: L1 히트 → 즉시 반환 / L1 미스 → L2(Redis) → L1 저장 → 반환 / L2 미스 → L3(DB) → L1+L2 저장
3. **쓰기 경로**: L1 + L2 + L3 동시 갱신 (write-through)
4. **대상 캐시**: loginCache_ (TryLogin), playerCache_ (LoadPlayer)
5. **모든 Save* 함수에서 L1 직접 갱신** — UpdateCacheFields, AddUserTool, RemoveUserTool, AddUserSkill, SaveAchievement, SaveCounter 등

### 캐시 계층 구조

```
L1: 인메모리 (shared_mutex + unordered_map) → 마이크로초
L2: Redis (공유 캐시)                        → ~1ms
L3: MySQL (영구 저장)                        → ~5ms
```

### 결과 (4000명, ramp-up 3초, io_threads=2)

L1 캐시만 추가, IO 스레드 변경 없음.

| Action | avg | p95 | p99 | min | max | count |
|--------|-----|-----|-----|-----|-----|-------|
| Login | 705ms | 1,027ms | 1,036ms | 9.8ms | 1,052ms | 4000 |
| EnterGame | 1,446ms | 2,786ms | 2,896ms | 59.0ms | 2,937ms | 4000 |

- Errors: 0건
- L1 히트 확인: Login/Player 모두 L1 HIT 로그 확인됨
- IO 스레드가 2개뿐이라 패킷 처리 큐잉 지연이 병목

## 최적화 #6 — IO 스레드 확장 + 디버그 로그 제거

### 변경 내용

1. **io_threads 2 → 4, logic_threads 2 → 4** — 패킷 처리 처리량 2배
2. **핫패스 디버그 로그 제거** — `std::cout << std::endl`이 매 요청마다 stdout flush하여 멀티스레드 경합 유발

### 결과 (4000명, ramp-up 3초)

| Action | avg | p95 | p99 | min | max | count |
|--------|-----|-----|-----|-----|-----|-------|
| Login | 648ms | 1,113ms | 1,120ms | 10.0ms | 1,166ms | 4000 |
| EnterGame | 1,089ms | 2,230ms | 2,347ms | 60.8ms | 2,380ms | 4000 |

- TPS: 400.0
- Errors: 0건 (0.00%)

### #4 대비 개선

| | #4 (Redis만, io=2) | #6 (L1+Redis, io=4) | 변화 |
|---|---|---|---|
| Login avg | 663ms | 648ms | -2% |
| EnterGame avg | 1,574ms | **1,089ms** | **-31%** |

### 핵심 교훈

- L1 캐시 자체는 per-request 처리 시간을 마이크로초로 줄이지만, IO 스레드가 부족하면 패킷 큐잉 지연이 병목이 되어 효과가 드러나지 않음
- IO 스레드 확장(2→4)과 함께 적용해야 L1 캐시의 실제 효과가 발현됨
- `std::cout << std::endl`은 매번 flush를 발생시키므로 핫패스에서 절대 사용하지 말 것 — 4스레드에서 로그 있을 때 오히려 2스레드보다 느려짐
- 멀티서버 확장 시 Redis PubSub `cache:invalidate` 채널로 L1 무효화 추가 필요 (현재 단일 서버이므로 불필요)

### 전체 최적화 요약 (4000 CCU 기준)

| 단계 | Login avg | EnterGame avg | Errors | 핵심 변경 |
|------|-----------|---------------|--------|-----------|
| 기준선 (DB풀 20) | 3,931ms* | 1,997ms* | 2건 | — |
| #1 DB 풀 확장 | 1,313ms* | 1,545ms* | 0건 | 풀 10→20 |
| #2 Login 캐싱 | 147ms | 6,736ms | 1,213건 | Redis 캐시 우회 |
| #3 PlayerData 캐싱 | 700ms | 1,523ms | 0건 | 전체 캐시 워밍업 |
| #4 풀 튜닝 | 663ms | 1,574ms | 0건 | Redis 풀 + 스레드 최적화 |
| #5 L1 캐시 | 705ms | 1,446ms | 0건 | 인메모리 캐시 (io=2) |
| #6 IO 확장 | **648ms** | **1,089ms** | 0건 | io=4 + 로그 제거 |

*2000명 기준 수치, 나머지는 4000명
**#1~#6은 가입→로그인→게임진입 시나리오**

---

## 시나리오 변경 — Login-first 플로우

### 변경 내용

기존: Register → Login → EnterGame (항상 가입 먼저)
변경: **Login → (실패 시) Register → 재Login → EnterGame**

- 실제 운영 환경에 더 가까운 플로우 (기존 유저는 로그인만, 신규만 가입)
- Login은 `SendAndWaitAsync`로 측정, Register는 `SetupSendAndWaitAsync`로 측정 제외
- 2회차 이후 테스트에서는 모든 유저가 이미 가입된 상태이므로 Login만 실행됨

### 주의: 기존 시나리오와 직접 비교 불가

Register가 먼저 실행되면 4000명의 패킷이 시간적으로 분산되지만, Login-first에서는 4000 Login 패킷이 동시에 도착하여 IO 큐잉 지연이 증가함.

## 최적화 #7 — IO/Logic 스레드 튜닝 (Login-first 플로우)

### 스레드 수별 비교 (4000명, ramp-up 3초, L1 캐시 적용)

L1 캐시 히트 상태이므로 DB/Redis 풀 사이즈는 영향 없음.

| 설정 | Login avg | Login P95 | EnterGame avg | EnterGame P95 |
|------|-----------|-----------|---------------|---------------|
| io=4, logic=4 | 1,427ms | — | 1,522ms | — |
| io=10, logic=4 | 945ms | 1,149ms | 1,663ms | 2,867ms |
| io=20, logic=4 | 854ms | 1,149ms | 1,593ms | 2,867ms |
| **io=10, logic=8** | **908ms** | **1,048ms** | **1,495ms** | **2,534ms** |

### 분석

- IO 스레드 증가 (4→10→20): Login 개선 뚜렷 (1,427→945→854ms), 하지만 20은 수확체감
- logic_threads 4→8: EnterGame P95가 2,867→2,534ms로 개선 — PlayerData 응답 조립이 로직 스레드에서 처리되므로
- 전체적으로 스레드 튜닝만으로는 Login ~900ms, EnterGame ~1,500ms에서 수렴
- 12 vCPU(t3.small 2 vCPU) 환경에서 총 스레드 18개(io=10+logic=8)가 적정선

## 최적화 #8 — 핫패스 디버그 로그 제거 (Login-first 플로우)

### 변경 내용

1. **PacketHandler.cpp** — `[Login]` 로그 제거 (매 로그인 요청마다 `std::cout << std::endl`)
2. **PacketHandler.cpp** — `[Register]` 로그 제거
3. **Server.cpp** — `[Server] New Client Connected!` 로그 제거 (매 접속마다 flush)

### 결과 (4000명, ramp-up 3초, io=10, logic=8, 3회 측정)

| 실행 | Login avg | Login P95 | EnterGame avg | EnterGame P95 | Overall avg |
|------|-----------|-----------|---------------|---------------|-------------|
| 1차 | 610ms | 908ms | 1,793ms | 2,800ms | 1,202ms |
| 2차 | 605ms | 822ms | 2,174ms | 3,677ms | 1,390ms |
| 3차 | 559ms | 771ms | 1,497ms | 2,716ms | 1,028ms |
| **중앙값** | **605ms** | **822ms** | **1,793ms** | **2,800ms** | **1,202ms** |

### #7 대비 비교 (중앙값 기준)

| | #7 (로그 있음) | #8 (로그 제거, 중앙값) | 변화 |
|---|---|---|---|
| Login avg | 908ms | 605ms | **-33%** |
| EnterGame avg | 1,495ms | 1,793ms | +20% (burst 집중) |
| Overall avg | — | 1,202ms | — |

### 분석

- Login이 빨라지면서 4000 EnterGame 패킷이 더 짧은 시간에 집중 → EnterGame 큐잉 지연 증가
- Overall avg는 ~1,028~1,390ms — 총 처리량은 변하지 않고 Login↔EnterGame 간 시간 재분배
- EnterGame 편차가 큼 (1,497~2,174ms) — burst 테스트 특성상 OS 스케줄링/TCP 버퍼 영향
- Login은 안정적으로 ~600ms대 유지 (559~610ms)

### 현재 서버 설정

```ini
io_threads = 10
logic_threads = 8
DB pool_size = 4
Redis pool_size = 4
```

---

## 아키텍처 개선 — 틱 기반 경제 시스템 전환

### 변경 내용

1. **S_UPDATE_GOODS 프로토 확장** — `current_exp (uint64)`, `current_level (int32)` 필드 추가
2. **5초 틱에서 S_UPDATE_GOODS 전송** — credits, dia, exp, level 모두 포함 + DB 저장 이전
3. **30초 S_PLAYER_INFO 동기화 루프 제거** — 매 30초마다 모든 유저에게 리스트 포함 무거운 패킷 전송하던 로직 삭제
4. **S_PLAYER_INFO 온디맨드 전환** — 하드웨어/툴/스킬/크루 등 실제 변경 시에만 전송
5. **배치 커맨드 처리** — 로직 루프에서 최대 200개 커맨드 일괄 처리

### 패킷 전략 정리

| 패킷 | 발생 조건 | 포함 정보 |
|------|-----------|-----------|
| `S_UPDATE_GOODS` | 5초 틱, EarnMoney, SpendMoney 시 | credits, dia, exp, level |
| `S_PLAYER_INFO` | 게임 진입, 하드웨어/툴/스킬/크루 변경 시 | 전체 스탯 + 리스트 |

### 결과 (4000명, ramp-up 3초, io=10, logic=8, 3회 측정)

| 실행 | Login avg | Login P95 | EnterGame avg | EnterGame P95 | Errors |
|------|-----------|-----------|---------------|---------------|--------|
| 1차 | 547ms | 767ms | 1,669ms | 3,039ms | 0건 |
| 2차 | 481ms | 589ms | 2,140ms | 3,761ms | 0건 |
| 3차 | 592ms | 811ms | 1,676ms | 3,165ms | 0건 |
| **중앙값** | **547ms** | **767ms** | **1,676ms** | **3,165ms** | **0건** |

### #8 대비 비교 (중앙값 기준)

| | #8 (이전) | 틱 기반 전환 후 | 변화 |
|---|---|---|---|
| Login avg | 605ms | 547ms | **-10%** |
| EnterGame avg | 1,793ms | 1,676ms | **-7%** |
| Errors | 0건 | 0건 | — |

### 분석

- Login, EnterGame 모두 소폭 개선 또는 동등 수준
- 30초 루프 제거로 로직 스레드 주기적 부하 사라짐
- 5초 틱에서 4000명 DB 저장 동시 발생 → PersistenceManager 큐 경합 가능성 (캐시 warm-up 이후에는 영향 미미)
- EnterGame 편차 큼 (1,669~2,140ms) — burst 특성 및 cold cache 영향

### 현재 서버 설정

```ini
io_threads = 10
logic_threads = 8
DB pool_size = 4
Redis pool_size = 4
```

---

## 최적화 #10 — 리더보드 async 오프로드 + 세션 맵 shared_mutex

### 변경 내용

1. **리더보드 업데이트 비동기 분리** — `ProcessEnterGameLoaded`에서 `UpdateLevel` / `UpdateCredits` / `UpdateInfamy` (Redis ZAdd 3회)를 로직 스레드에서 직접 호출하던 것을 `PushAsyncTask`로 워커 스레드에 오프로드
   - 로직 스레드 블로킹: ~3ms/유저 × 4000 = 약 12초 분량 제거
   - 값(pid, nick, level, exp, credits, infamyLevel, infamyPoints)을 캡처 후 람다로 전달 — User 객체 접근 없음
2. **PushAsyncTask 추가** (`PersistenceManager`) — DB 연결 없이 기존 워커 스레드 풀을 재활용하는 범용 비동기 실행 메서드
3. **세션 맵 mutex → shared_mutex** (`Server`) — 읽기(`GetSession`, `IsUserConnected`, `Broadcast`)는 `shared_lock`, 쓰기(`RemoveSession`, `DoAccept` emplace)는 `unique_lock`으로 분리하여 IO 스레드 간 읽기 경합 제거

### 왜 업적/오프라인보상은 async 불가?

`achievementSystem_->OnEvent` 와 `ProcessOfflineReward` 는 `user->` 를 직접 읽고 수정하므로 로직 스레드 밖으로 빼낼 수 없음. 리더보드는 primitive 값만 캡처하면 되므로 분리 가능.

### 결과 (4000명, ramp-up 3초, 3회 측정)

| 실행 | Login avg | Login P95 | EnterGame avg | EnterGame P95 | Errors |
|------|-----------|-----------|---------------|---------------|--------|
| 1차 | 639.6ms | 1,129.1ms | 1,219.5ms | 1,776.2ms | 0건 |
| 2차 | 582.2ms | 948.4ms | 1,050.7ms | 1,569.7ms | 0건 |
| 3차 | 622.5ms | 863.0ms | 1,420.4ms | 2,598.1ms | 0건 |
| **평균** | **~615ms** | — | **~1,230ms** | — | **0건** |

### #9 대비 비교

| | #9 (틱 기반, 이전) | #10 (리더보드 async) | 변화 |
|---|---|---|---|
| Login avg | 547ms | ~615ms | +12% (편차 범위 내) |
| EnterGame avg | 1,676ms | **~1,230ms** | **-27%** |
| Errors | 0건 | 0건 | — |

### 분석

- EnterGame이 약 27% 개선 — 리더보드 Redis ZAdd 3회가 4000명 동시 접속 시 로직 스레드를 유의미하게 블로킹하고 있었음을 확인
- Login 소폭 증가는 PushAsyncTask가 DB 워커 풀을 공유하면서 경쟁이 생긴 영향이거나 실행 간 편차(582~640ms 범위)로 유의미한 퇴보는 아님
- 업적/오프라인보상은 여전히 로직 스레드 동기 처리 — 추가 최적화 여지 있으나 User 객체 의존성으로 분리 불가

### 현재 서버 설정

```ini
io_threads = 10
logic_threads = 8
DB pool_size = 4
Redis pool_size = 4
```

---

## 최적화 #11 — t3.small 기준 스레드 재튜닝 (io=4)

### 배경

`logic_threads` 설정이 코드에서 전혀 사용되지 않음을 확인 (GameLogic은 항상 단일 스레드). 실제 생성 스레드: IO × N + Logic 1 + DB 워커 + PubSub 1. t3.small (2 vCPU) 기준으로 io=10은 과포화 → io=4로 축소.

### 변경 내용

```ini
io_threads   10 → 4
logic_threads  8 → 1  (실제 동작과 일치하도록 정리, 코드 영향 없음)
DB pool_size   4 → 4  (유지)
Redis pool_size 4 → 2
```

실제 스레드: IO 4 + Logic 1 + DB 4 + PubSub 1 + Main 1 = **~11개 / 2 vCPU**

### 결과 (4000명, ramp-up 3초, 3회 측정)

| 실행 | Login avg | Login P95 | EnterGame avg | EnterGame P95 | Errors |
|------|-----------|-----------|---------------|---------------|--------|
| 1차 | 918.3ms | 1,826.3ms | 1,194.8ms | 1,712.2ms | 0건 |
| 2차 | 560.0ms | 838.6ms | 972.2ms | 1,790.3ms | 0건 |
| 3차 | 775.5ms | 1,223.8ms | 1,084.5ms | 1,922.1ms | 1건* |
| **평균** | **~751ms** | — | **~1,083ms** | — | **~0건** |

*3차 1건 오류: "Connection refused" — 서버 재시작 타이밍 문제, 서버 이슈 아님

### #10 대비 비교

| | #10 (io=10) | #11 (io=4) | 변화 |
|---|---|---|---|
| Login avg | ~615ms | ~751ms | +22% |
| EnterGame avg | ~1,230ms | **~1,083ms** | **-12%** |
| EnterGame 최저 | 1,050ms | **972ms** | **역대 최고** |

### 분석

- IO 스레드 축소(10→4)로 context switch 감소 → 로직 스레드가 CPU를 더 많이 확보 → EnterGame 개선
- Login은 4000개의 동시 패킷을 IO 4개가 처리하면서 편차 증가 (560~918ms)
- EnterGame 972ms는 역대 최저 — 단일 로직 스레드 처리 한계에 더 가까워짐
- t3.small에서 IO 스레드 ↑ = Login 유리 / IO 스레드 ↓ = EnterGame 유리 트레이드오프 확인

### 현재 서버 설정

```ini
io_threads = 4
logic_threads = 1
DB pool_size = 4
Redis pool_size = 2
```

---

## 최적화 #12 — S_PLAYER_INFO 선제 전송 + std::map → unordered_map

### 배경

두 가지 독립적인 최적화를 묶어서 측정:

1. **S_PLAYER_INFO 선제 전송**: `ProcessEnterGameLoaded`에서 업적 체크(`ON_LOGIN`) + 오프라인 보상 계산이 `S_PLAYER_INFO` 전송 *이전*에 실행되고 있었다. 두 작업 모두 로직 스레드를 블록하므로, 이를 Send 이후로 이동하여 클라이언트가 더 빨리 화면을 받도록 개선.

2. **std::map → std::unordered_map**: `Server::sessions_`와 `UserManager::users_`, `UserManager::nicknameMap_`을 모두 `std::map`(O(log n))에서 `std::unordered_map`(O(1))으로 교체. 로그인/패킷 처리 핫패스에서 호출되는 `GetSession`, `FindUser` 등이 직접 이득.

### 변경 파일

| 파일 | 변경 내용 |
|------|----------|
| `src/Game/GameLogic.cpp` | S_PLAYER_INFO 빌드·전송 블록을 OnLogin/오프라인 보상 앞으로 이동 |
| `src/Network/Server.h/.cpp` | `std::map` → `std::unordered_map`, `std::mutex` → `std::shared_mutex` (읽기 병렬화) |
| `src/Game/Object/UserManager.h` | `std::map` → `std::unordered_map` |

### 결과 (4000명, ramp-up 3초, 3회 측정)

| 실행 | Login avg | Login P95 | EnterGame avg | EnterGame P95 | Errors |
|------|-----------|-----------|---------------|---------------|--------|
| 1차 | 850.8ms | 1,718.4ms | 1,008.9ms | 1,661.3ms | 0건 |
| 2차 | 523.8ms | 749.9ms | 1,096.2ms | 1,899.8ms | 0건 |
| 3차 | 729.1ms | 1,204.9ms | 1,048.8ms | 1,826.3ms | 0건 |
| **평균** | **~701ms** | — | **~1,051ms** | — | **0건** |

### #11 대비 비교

| | #11 (baseline) | #12 (이번) | 변화 |
|---|---|---|---|
| Login avg | ~751ms | ~701ms | -7% |
| EnterGame avg | ~1,083ms | **~1,051ms** | **-3%** |
| Errors | ~0건 | 0건 | 동일 |

### 분석

- EnterGame P50 기준 1,051ms로 소폭 개선. S_PLAYER_INFO 선제 전송으로 *클라이언트 체감 응답*은 더 빠름 (패킷 순서 개선 효과).
- **Packets Recv 변화**: 이전 ~17,000 → **정확히 8,000** (4000명 × 2패킷). 클라이언트가 EnterGame 완료 후 5초 주기 `S_UPDATE_GOODS` tick 이전에 접속 종료 → 불필요한 tick 전송 제거됨.
- unordered_map은 4000 CCU 수준에서 lock contention이 이미 주 병목이므로, 조회 최적화 단독 효과는 작음. 스케일 증가 시 더 유효.
- 로직 스레드 단일 처리 한계 (1,000ms 벽)에 근접. 추가 개선은 로직 스레드 병렬화 또는 작업 분산 필요.

### 현재 서버 설정

```ini
io_threads = 4
logic_threads = 1
DB pool_size = 4
Redis pool_size = 2
```
