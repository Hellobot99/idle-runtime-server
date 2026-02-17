using GameClient.Network.Gen;

class NormalPlayScenario : IScenario
{
    public async Task RunAsync(VirtualClient client, CancellationToken ct)
    {
        // 게임 진입
        var playerInfoBody = await client.SendAndWaitAsync(new C_EnterGame { PlayerUid = client.PlayerUid },
            VirtualClient.PKT_C_ENTER_GAME, VirtualClient.PKT_S_PLAYER_INFO, "EnterGame");

        int cpuLevel = 1, ramLevel = 1, netLevel = 1, maxClear = 0;

        if (playerInfoBody != null)
        {
            var info = S_PlayerInfo.Parser.ParseFrom(playerInfoBody);
            cpuLevel = info.CpuLevel;
            ramLevel = info.RamLevel;
            netLevel = info.NetworkLevel;
        }

        // 액션 루프
        var rng = new Random(client.Index);
        while (!ct.IsCancellationRequested)
        {
            int roll = rng.Next(100);

            if (roll < 5)
            {
                // 채팅 (5%)
                await client.SendFireAndForget(
                    new C_Chat { Message = $"test_{rng.Next(9999)}", Type = ChatType.Normal },
                    VirtualClient.PKT_C_CHAT);
            }
            else if (roll < 15)
            {
                // 수동 클릭 (10%)
                await client.SendAndWaitAsync(
                    new C_ManualClick { ClickCount = rng.Next(1, 50) },
                    VirtualClient.PKT_C_MANUAL_CLICK, VirtualClient.PKT_S_MANUAL_CLICK, "ManualClick");
            }
            else if (roll < 25)
            {
                // 하드웨어 업그레이드 (10%)
                int hwType = rng.Next(1, 4);
                await client.SendAndWaitAsync(
                    new C_UpgradeHardware { HardwareType = hwType },
                    VirtualClient.PKT_C_UPGRADE_HARDWARE, VirtualClient.PKT_S_UPGRADE_HARDWARE, "Upgrade");
                switch (hwType)
                {
                    case 1: cpuLevel++; break;
                    case 2: ramLevel++; break;
                    case 3: netLevel++; break;
                }
            }
            else if (roll < 30)
            {
                // 리더보드 조회 (5%)
                await client.SendAndWaitAsync(
                    new C_Leaderboard { Type = rng.Next(1, 4) },
                    VirtualClient.PKT_C_LEADERBOARD, VirtualClient.PKT_S_LEADERBOARD, "Leaderboard");
            }
            else
            {
                // 메가코프 (70%)
                var megaInfoBody = await client.SendAndWaitAsync(new C_MegaCorpInfo { },
                    VirtualClient.PKT_C_MEGACORP_INFO, VirtualClient.PKT_S_MEGACORP_INFO, "MegaCorp Info");

                if (megaInfoBody == null) continue;

                var megaInfo = S_MegaCorpInfo.Parser.ParseFrom(megaInfoBody);
                maxClear = megaInfo.MaxClearedId;

                await client.SendAndWaitAsync(new C_EnterMegaCorp { StageId = maxClear + 1 },
                    VirtualClient.PKT_C_ENTER_MEGACORP, VirtualClient.PKT_S_ENTER_MEGACORP, "Enter MegaCorp");

                await Task.Delay(rng.Next(5000), ct);

                double cpuFactor = 100.0 * cpuLevel * 1.2;
                double ramFactor = 1.0 + ramLevel * 0.1;
                double netFactor = 1.0 + netLevel * 0.05;
                long dps = (long)(cpuFactor * ramFactor * netFactor);

                await client.SendAndWaitAsync(new C_ClearMegaCorp { StageId = maxClear + 1, DamageDealt = dps * 5 },
                    VirtualClient.PKT_C_CLEAR_MEGACORP, VirtualClient.PKT_S_CLEAR_MEGACORP, "Clear MegaCorp");
            }

            // 랜덤 딜레이 0.5~2초
            await Task.Delay(rng.Next(500, 2001), ct);
        }
    }
}
