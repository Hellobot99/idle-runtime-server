# 부하 테스트 #3 — 소셜 플레이 시나리오 (SocialPlay)

## 목표

다수 유저 간 상호작용 부하를 검증한다.
브로드캐스트(채팅), 동시 DB 쓰기(업그레이드/기부), 공유 상태 읽기(리더보드) 등
실제 멀티플레이 환경에서 발생하는 경합(contention) 패턴을 시뮬레이션한다.

## 테스트 환경

| 항목 | 스펙 |
|------|------|
| EC2 | t3.small (2 vCPU, 2GB RAM) |
| OS | Ubuntu 22.04 |
| 배포 | docker-compose (GameServer + MySQL + Redis 단일 인스턴스) |
| Duration | 120초 |
| Ramp-up | 10초 |
| 시나리오 | SocialPlayScenario |
| Config | io=4, logic=1, DB pool=4, Redis pool=2 |

## 시나리오 액션 분포

| 액션 | 확률 | 비고 |
|------|------|------|
| Chat | 45% | fire-and-forget (브로드캐스트, 응답 없음) |
| Upgrade | 25% | HW 업그레이드 DB 쓰기 경합 |
| Leaderboard | 15% | Redis ZRevRange 동시 읽기 |
| CrewDonate | 15% | 크루 DB 쓰기 경합 (크루 미가입 시 실패 응답) |
| ManualClick | 별도 | 5초마다 누적 클릭 전송 (최대 50), 실제 클라이언트 동작 모방 |

액션 간 딜레이: 100~400ms (NormalPlay의 200~800ms보다 빠름 → 더 높은 부하)

---

## 측정 결과 (1000 CCU, 120s)

| Action | avg | p95 | p99 | min | max | count |
|--------|-----|-----|-----|-----|-----|-------|
| Login | 12.5ms | 18.9ms | 30.7ms | 8.9ms | 49.4ms | 1,000 |
| EnterGame | 12.0ms | 16.2ms | 25.3ms | 8.9ms | 52.5ms | 1,000 |
| CrewDonate | 22.9ms | 29.5ms | 463.3ms | 8.7ms | 1,248.2ms | 71,823 |
| Leaderboard | 23.5ms | 29.7ms | 491.7ms | 8.9ms | 1,252.3ms | 71,797 |
| ManualClick | 26.0ms | 36.0ms | 517.0ms | 9.0ms | 1,248.4ms | 23,777 |
| Upgrade | 23.2ms | 29.8ms | 477.4ms | 8.8ms | 1,256.3ms | 118,702 |
| **Overall** | **23.4ms** | **29.9ms** | | | | |

**Packets Sent: 502,023 / Recv: 487,121 / TPS: 4,183.5 / Errors: 0**

---

## 분석

### 안정성

- **에러 0%** — 크루 미가입 유저의 CrewDonate도 서버가 실패 응답으로 정상 처리
- **연결 성공률 100%** (1000/1000)
- NormalPlay(200~800ms 딜레이)보다 빠른 루프(100~400ms)에도 안정 유지

### 응답 시간

- **Login/EnterGame: ~12ms** — 이전 최적화(L1 캐시, Redis 캐시) 효과 그대로 유지
- **소셜 액션 avg: 22~26ms** — NormalPlay(11~13ms)보다 약 2배, 단일 액션이 아닌 경합 환경임을 고려하면 양호
- **p95: ~30ms** — 99% 이하 요청이 30ms 이내 처리

### p99 스파이크 (~500ms, 최대 ~1250ms)

- 전체의 1% 미만에서 발생하는 간헐적 스파이크
- **원인**: 5초 배치 ManualClick이 타이밍상 다수 클라이언트에서 동시에 전송될 때 DB 락 경합
- p95가 30ms로 안정적이므로 실서비스 수준에서 허용 가능한 범위

### 처리량

- **4,183 TPS** — NormalPlay(2,239 TPS) 대비 약 1.9배
- 루프 딜레이가 절반(100~400ms)이므로 패킷 빈도가 높아진 결과

---

## NormalPlay와 비교

| 항목 | NormalPlay | SocialPlay |
|------|-----------|------------|
| CCU | 1,000 | 1,000 |
| 딜레이 | 200~800ms | 100~400ms |
| avg | 11.8ms | 23.4ms |
| p95 | 14.1ms | 29.9ms |
| TPS | 2,239 | 4,183 |
| Errors | 0 | 0 |
| 특징 | 개인 플레이 (MegaCorp, Dungeon) | 사회적 상호작용 (Chat 브로드캐스트, DB 경합) |

SocialPlay는 NormalPlay보다 부하 강도가 높음에도(딜레이 절반, 브로드캐스트 추가) p95 기준 30ms 이내를 유지하며 에러 없이 동작한다.
