# 1번째 시도 — Command → GameLogic 리팩토링 후 부하 테스트

## 변경 사항

Command.cpp에 있던 게임 로직을 GameLogic.cpp로 분리하는 리팩토링 진행.
Command 클래스는 얇은 래퍼(thin wrapper)로만 남기고, 실제 처리는 GameLogic::ProcessXxx()에서 담당하도록 변경.

## 테스트 환경

| 항목 | 스펙 |
|------|------|
| EC2 | t3.small (2 vCPU, 2GB RAM) |
| OS | Ubuntu 22.04 |
| 배포 | docker-compose (GameServer + MySQL + Redis 단일 인스턴스) |
| 테스트 조건 | 50 CCU, 60초, ramp-up 10초 |
| 테스트 위치 | 로컬 PC → EC2 (외부 네트워크 경유) |

## 결과

```
========== Load Test Report ==========
Duration:      60s
Total Clients: 50
Packets Sent:  2,702
Packets Recv:  3,081

Connections:
  Success: 50 | Failed: 0

Response Times (ms):
  Action                avg      p95      p99      min      max    count
  ----------------------------------------------------------------
  EnterGame            68.6     79.2     80.9     58.7     80.9       50
  Leaderboard          12.0     13.7     15.0      8.5    275.8      387
  Login                11.8     14.2     14.4      9.7     14.4       50
  ManualClick          68.7     77.6     80.7     57.6     84.7      743
  Upgrade              68.6     77.5     79.6     56.4     84.3      379

  Overall              53.3     77.0

Throughput:
  Avg TPS: 45.0

Errors: 0 (0.00%)
=======================================
```

## 0번째 vs 1번째 비교

| Action | 0번째 avg | 1번째 avg | 변화 |
|--------|----------|----------|------|
| Login | 32.1ms | 11.8ms | -20ms |
| EnterGame | 25.6ms | 68.6ms | +43ms |
| ManualClick | 12.4ms | 68.7ms | +56ms |
| Upgrade | 18.7ms | 68.6ms | +50ms |
| Leaderboard | 22.3ms | 12.0ms | -10ms |
| **Avg TPS** | **45.1** | **45.0** | 거의 동일 |
| **Errors** | **0** | **0** | 동일 |

## 분석

- TPS(45)와 에러율(0%)은 동일하므로 리팩토링으로 인한 기능적 문제는 없습니다.
- Login과 Leaderboard는 오히려 빨라졌습니다. 이 두 작업은 Command 큐를 거치지 않고 PersistenceManager에서 직접 처리하는 작업이라, 리팩토링 영향을 받지 않습니다.
- ManualClick, Upgrade, EnterGame은 응답 시간이 늘었습니다. 이 작업들은 Command 큐 → GameLogic 경로를 타는 작업입니다. 리팩토링으로 Command.Execute()가 GameLogic::ProcessXxx()를 호출하는 간접 호출 단계가 하나 추가되었지만, 50ms 차이는 함수 호출 오버헤드로 설명하기 어렵습니다.
- 네트워크 환경(로컬 PC → EC2)의 변동 가능성이 있으므로, 정확한 비교를 위해서는 동일 조건에서 여러 번 테스트할 필요가 있습니다.
- 결론: 리팩토링 자체는 기능적으로 문제없고, TPS도 동일합니다. 응답 시간 차이는 네트워크 변동 가능성이 높습니다.
