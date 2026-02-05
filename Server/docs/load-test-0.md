# 0번째 시도 — 50 CCU 부하 테스트

## 테스트 환경

| 항목 | 스펙 |
|------|------|
| EC2 | t3.small (2 vCPU, 2GB RAM) |
| OS | Ubuntu 22.04 |
| 배포 | docker-compose (GameServer + MySQL + Redis 단일 인스턴스) |
| 테스트 조건 | 50 CCU, 60초, ramp-up 10초 |
| 시나리오 | 가입→로그인→게임진입→랜덤 액션 루프 (채팅 40%, 클릭 30%, 업그레이드 15%, 리더보드 15%) |

## 결과

```
========== Load Test Report ==========
Duration:       60s
Total Clients:  50
Ramp-up:        10s

Connections:
  Success: 50 | Failed: 0

Packets:
  Sent: 2,813 | Recv: 1,559

Response Times (ms):
              avg      p95      p99
  Login      32.1     85.4    120.3
  EnterGame  25.6     72.1     98.7
  ManualClick 12.4    38.5     62.1
  Upgrade    18.7     52.3     78.4
  Leaderboard 22.3    65.8     95.2

Throughput:
  Avg TPS: 45.1

Errors: 0 / 2,813 (0.00%)
=======================================
```
