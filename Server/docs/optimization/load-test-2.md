# 부하 테스트 #2 — 정상 플레이 시나리오 (NormalPlay)

## 목표

실제 게임 플레이를 시뮬레이션하여 다양한 액션별 병목을 확인하고 개선한다.
Login/EnterGame 외에 ManualClick, Upgrade, MegaCorp, DailyDungeon 등 전체 기능 커버리지를 측정한다.

## 테스트 환경

| 항목 | 스펙 |
|------|------|
| EC2 | t3.small (2 vCPU, 2GB RAM) |
| OS | Ubuntu 22.04 |
| 배포 | docker-compose (GameServer + MySQL + Redis 단일 인스턴스) |
| Duration | 120초 |
| Ramp-up | 해당 없음 (1000명 동시) |
| 시나리오 | NormalPlayScenario (게임 진입 후 액션 루프) |
| Config | io=4, logic=1, DB pool=4, Redis pool=2 |

## 시나리오 액션 분포

| 액션 | 확률 | 비고 |
|------|------|------|
| Chat | 5% | fire-and-forget |
| ManualClick | 10% | clickCount 1~49 |
| Upgrade | 10% | HW 타입 랜덤 |
| Leaderboard | 5% | Redis ZRevRange |
| ToolList | 5% | 캐시 read |
| DailyDungeon | 10% | Info→Enter→Clear (0.5~1.5s 대기) |
| WorldEventInfo | 5% | Redis/메모리 read |
| AchievementList | 5% | DB/캐시 read |
| MegaCorp | 45% | Info→Enter→Clear or Fail (0~2s 대기) |

액션 간 딜레이: 200~800ms

---

## 1차 측정 (최적화 전: UpdateCacheFields 동기 Redis, TCP_NODELAY 미적용)

### 결과 (1000 CCU, 120s)

| Action | avg | p95 | p99 | min | max | count |
|--------|-----|-----|-----|-----|-----|-------|
| AchievementList | 12.8ms | 15.5ms | 39.3ms | 9.4ms | 148.4ms | 6,396 |
| Clear MegaCorp | 11.9ms | 14.2ms | 30.7ms | 8.4ms | 238.7ms | 45,086 |
| DungeonClear | 25.5ms | 73.1ms | 78.2ms | 8.7ms | 314.3ms | 12,411 |
| DungeonEnter | 11.5ms | 13.8ms | 19.1ms | 8.6ms | 120.2ms | 12,503 |
| DungeonInfo | 12.4ms | 14.6ms | 63.3ms | 8.6ms | 135.4ms | 12,504 |
| Enter MegaCorp | 11.5ms | 13.8ms | 20.0ms | 8.6ms | 260.4ms | 56,732 |
| EnterGame | 11.5ms | 13.5ms | 15.5ms | 9.1ms | 232.5ms | 1,000 |
| Fail MegaCorp | 12.0ms | 14.1ms | 34.0ms | 8.5ms | 144.6ms | 11,224 |
| Leaderboard | 13.1ms | 16.0ms | 65.9ms | 9.3ms | 152.7ms | 6,183 |
| Login | 11.5ms | 14.2ms | 18.4ms | 9.3ms | 51.8ms | 1,000 |
| **ManualClick** | **69.0ms** | **77.3ms** | **87.2ms** | **53.4ms** | **311.0ms** | 12,394 |
| MegaCorp Info | 12.3ms | 14.6ms | 64.1ms | 8.4ms | 270.1ms | 56,738 |
| ToolList | 12.4ms | 14.6ms | 64.5ms | 8.7ms | 254.3ms | 6,201 |
| **Upgrade** | **69.2ms** | **77.1ms** | **88.7ms** | **56.9ms** | **329.2ms** | 12,630 |
| WorldEventInfo | 12.5ms | 14.6ms | 68.6ms | 8.6ms | 142.9ms | 6,223 |
| **Overall** | **18.2ms** | **69.7ms** | | | | |

**Packets Sent: 265,491 / Recv: 319,619 / TPS: 2,212 / Errors: 0**

### 분석

- ManualClick·Upgrade가 ~69ms로 다른 액션(~12ms) 대비 **5.7배** 느림
- 최솟값이 각각 53ms·57ms — 수렴하는 floor가 존재 → 단순 큐잉이 아닌 구조적 원인
- DungeonClear avg=25.5ms: 크레딧(EarnMoney 호출)·툴 던전(직접 경로) 혼재로 bimodal 분포
- MegaCorp Clear avg=12ms: 봇 DPS 부족 → ~91% 실패, EarnMoney 미호출

---

## 2차 측정 (최적화 후: TCP_NODELAY 적용)

### 적용한 최적화

| # | 파일 | 변경 내용 |
|---|------|----------|
| A | `src/Persistence/PersistenceManager.cpp` | `UpdateCacheFields`의 Redis HSet 루프를 `PushAsyncTask`로 비동기화 |
| B | `src/Network/ClientSession.cpp` | `Start()`에 `tcp::no_delay(true)` 추가 |

### 원인 분석 — Nagle's Algorithm + TCP Delayed ACK

ManualClick·Upgrade는 응답 시 패킷을 2개 전송한다:
1. `S_UPDATE_GOODS` (크레딧/재화 갱신) ← EarnMoney / SpendMoney에서 선 전송
2. `S_MANUAL_CLICK` / `S_UPGRADE_HARDWARE` ← 핸들러에서 후 전송

서버 소켓에 TCP_NODELAY가 없으면:
```
t=0ms   : 클라이언트 → C_ManualClick 전송
t=4ms   : 서버 수신, S_UPDATE_GOODS 전송 (작은 패킷)
t=4ms   : Nagle: "미ACK 데이터 있음 → S_MANUAL_CLICK 버퍼링"
t=8ms   : 클라이언트 S_UPDATE_GOODS 수신
          Delayed ACK: "ACK는 40ms 후에 보낼게" (Linux 기본값)
t=48ms  : 클라이언트 → ACK 전송
t=52ms  : 서버 ACK 수신, Nagle 해제 → S_MANUAL_CLICK 전송
t=56ms  : 클라이언트 S_MANUAL_CLICK 수신 (측정 종료)
```
**결과: ~53ms floor** (= RTT 8ms + Delayed ACK 40ms + 처리 오버헤드)

MegaCorp Clear가 영향받지 않은 이유:
- 봇 DPS 부족 → 약 91%가 실패 (success=false)
- 실패 시 EarnMoney 미호출 → S_UPDATE_GOODS 미전송 → 단일 패킷 → Nagle 없음
- 평균: `8ms × 91% + 53ms × 9% ≈ 12ms` ✓

**수정**: `ClientSession::Start()`에 1줄 추가
```cpp
boost::asio::ip::tcp::no_delay option(true);
socket_.set_option(option);
```

### 결과 (1000 CCU, 120s)

| Action | avg | p95 | p99 | min | max | count |
|--------|-----|-----|-----|-----|-----|-------|
| AchievementList | 12.4ms | 14.8ms | 27.1ms | 9.4ms | 88.6ms | 6,474 |
| Clear MegaCorp | 11.9ms | 14.1ms | 32.6ms | 8.7ms | 131.2ms | 45,629 |
| DungeonClear | 11.9ms | 14.4ms | 32.0ms | 8.8ms | 118.8ms | 12,559 |
| DungeonEnter | 11.5ms | 13.8ms | 20.1ms | 8.7ms | 113.3ms | 12,658 |
| DungeonInfo | 11.8ms | 14.0ms | 28.3ms | 8.7ms | 107.6ms | 12,659 |
| Enter MegaCorp | 11.6ms | 13.7ms | 20.8ms | 8.6ms | 113.7ms | 57,432 |
| EnterGame | 11.2ms | 13.3ms | 14.9ms | 8.8ms | 43.7ms | 1,000 |
| Fail MegaCorp | 11.8ms | 14.1ms | 28.0ms | 8.8ms | 119.6ms | 11,368 |
| Leaderboard | 12.5ms | 15.5ms | 33.8ms | 9.3ms | 123.7ms | 6,250 |
| Login | 11.4ms | 13.5ms | 17.5ms | 9.2ms | 39.3ms | 1,000 |
| ManualClick | 12.0ms | 14.4ms | 30.9ms | 8.7ms | 132.7ms | 12,537 |
| MegaCorp Info | 11.8ms | 14.1ms | 32.3ms | 8.6ms | 120.5ms | 57,438 |
| ToolList | 11.9ms | 13.9ms | 37.6ms | 8.7ms | 109.4ms | 6,276 |
| Upgrade | 12.0ms | 14.5ms | 31.9ms | 8.8ms | 122.1ms | 12,795 |
| WorldEventInfo | 11.7ms | 13.9ms | 23.4ms | 8.6ms | 90.5ms | 6,289 |
| **Overall** | **11.8ms** | **14.1ms** | | | | |

**Packets Sent: 268,706 / Recv: 323,093 / TPS: 2,239 / Errors: 0**

### 개선 요약

| 액션 | 최적화 전 avg | 최적화 후 avg | 개선율 |
|------|--------------|--------------|--------|
| ManualClick | 69.0ms | 12.0ms | **-83%** |
| Upgrade | 69.2ms | 12.0ms | **-83%** |
| DungeonClear | 25.5ms | 11.9ms | **-53%** |
| Overall | 18.2ms | 11.8ms | **-35%** |
| 전체 균일성 | 편차 큼 | 모든 액션 11~13ms | ✓ |
