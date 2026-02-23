using GameClient.Network.Gen;

/// <summary>
/// SocialPlayScenario: 다수 유저 간 상호작용 부하 테스트
///
/// 목표: 브로드캐스트(채팅), 동시 DB 쓰기(업그레이드/기부), 공유 상태 읽기(리더보드) 부하 검증
///
/// 액션 비율:
///   35% Chat         - 채팅 브로드캐스트 부하 (fire-and-forget)
///   25% ManualClick  - 크레딧 계산 + DB 쓰기 동시성
///   20% Upgrade      - 하드웨어 업그레이드 DB 쓰기 경합
///   10% Leaderboard  - Redis 리더보드 동시 읽기
///   10% CrewDonate   - 크루 DB 쓰기 경합 (크루 없으면 실패 응답, 그래도 경로 테스트)
///
/// 딜레이: 100~400ms (NormalPlay의 200~800ms보다 빠름 → 더 높은 부하)
/// </summary>
class SocialPlayScenario : IScenario
{
    static readonly string[] ChatMessages =
    [
        "gg", "wp", "hello", "let's go", "nice", "lol", "good game",
        "gg wp", "rekt", "ez clap", "glhf", "brb", "afk", "back",
    ];

    public async Task RunAsync(VirtualClient client, CancellationToken ct)
    {
        // EnterGame
        var infoBody = await client.SendAndWaitAsync(
            new C_EnterGame { PlayerUid = client.PlayerUid },
            VirtualClient.PKT_C_ENTER_GAME, VirtualClient.PKT_S_PLAYER_INFO, "EnterGame");

        if (infoBody == null) return;

        var rng = new Random(client.Index);

        // ManualClick은 실제 클라이언트처럼 5초마다 누적 클릭을 한 번에 전송
        int pendingClicks = 0;
        var lastClickSent = DateTime.UtcNow;

        while (!ct.IsCancellationRequested)
        {
            int roll = rng.Next(100);

            try
            {
                // --- ManualClick: 5초마다 누적 클릭 전송 (실제 클라이언트 동작 모방) ---
                pendingClicks += rng.Next(1, 6); // 매 루프마다 1~5클릭 누적
                if ((DateTime.UtcNow - lastClickSent).TotalSeconds >= 5.0)
                {
                    int sendClicks = Math.Min(pendingClicks, 50); // 서버 최대치 50
                    await client.SendAndWaitAsync(
                        new C_ManualClick { ClickCount = sendClicks },
                        VirtualClient.PKT_C_MANUAL_CLICK, VirtualClient.PKT_S_MANUAL_CLICK, "ManualClick");
                    pendingClicks = 0;
                    lastClickSent = DateTime.UtcNow;
                }

                if (roll < 45)
                {
                    // --- Chat (45%): 브로드캐스트 부하 ---
                    // S_CHAT은 방 broadcast라 응답 보장 안 됨 → fire-and-forget
                    var msg = ChatMessages[rng.Next(ChatMessages.Length)];
                    await client.SendFireAndForget(
                        new C_Chat { Message = msg, Type = ChatType.Normal },
                        VirtualClient.PKT_C_CHAT);
                }
                else if (roll < 70)
                {
                    // --- UpgradeHardware (25%): DB 쓰기 경합 ---
                    int hwType = rng.Next(1, 4); // 1=CPU, 2=RAM, 3=Network
                    await client.SendAndWaitAsync(
                        new C_UpgradeHardware { HardwareType = hwType },
                        VirtualClient.PKT_C_UPGRADE_HARDWARE, VirtualClient.PKT_S_UPGRADE_HARDWARE, "Upgrade");
                }
                else if (roll < 85)
                {
                    // --- Leaderboard (15%): Redis 동시 읽기 ---
                    int lbType = rng.Next(0, 3); // 0=레벨, 1=크레딧, 2=악명
                    await client.SendAndWaitAsync(
                        new C_Leaderboard { Type = lbType },
                        VirtualClient.PKT_C_LEADERBOARD, VirtualClient.PKT_S_LEADERBOARD, "Leaderboard");
                }
                else
                {
                    // --- CrewDonate (15%): 크루 DB 경합 ---
                    // 크루 미가입 시 서버가 실패 응답 → 정상 처리, 경로 자체를 테스트
                    long amount = rng.Next(100, 10001);
                    await client.SendAndWaitAsync(
                        new C_CrewDonate { Amount = amount },
                        VirtualClient.PKT_C_CREW_DONATE, VirtualClient.PKT_S_CREW_DONATE, "CrewDonate");
                }
            }
            catch (OperationCanceledException) { break; }
            catch { /* 개별 액션 실패는 무시하고 계속 */ }

            await Task.Delay(rng.Next(100, 401), ct);
        }
    }
}
