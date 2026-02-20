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

        var rng = new Random(client.Index);

        while (!ct.IsCancellationRequested)
        {
            int roll = rng.Next(100);

            if (roll < 5)
            {
                // 채팅 (5%) - fire-and-forget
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
                // 하드웨어 업그레이드 (10%) — DB 쓰기 + 캐시 + S_PLAYER_INFO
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
                // 리더보드 조회 (5%) — Redis ZRevRangeWithScores
                await client.SendAndWaitAsync(
                    new C_Leaderboard { Type = rng.Next(1, 4) },
                    VirtualClient.PKT_C_LEADERBOARD, VirtualClient.PKT_S_LEADERBOARD, "Leaderboard");
            }
            else if (roll < 35)
            {
                // 툴 목록 조회 (5%) — 캐시 read
                await client.SendAndWaitAsync(
                    new C_ToolList { },
                    VirtualClient.PKT_C_TOOL_LIST, VirtualClient.PKT_S_TOOL_LIST, "ToolList");
            }
            else if (roll < 45)
            {
                // 일일 던전 (10%) — Info + Enter + Clear: DB 쓰기 + 보상
                int dungeonType = rng.Next(1, 3); // 1: 크레딧, 2: 툴

                await client.SendAndWaitAsync(
                    new C_DailyDungeonInfo { },
                    VirtualClient.PKT_C_DAILY_DUNGEON_INFO, VirtualClient.PKT_S_DAILY_DUNGEON_INFO, "DungeonInfo");

                await client.SendAndWaitAsync(
                    new C_EnterDailyDungeon { DungeonType = dungeonType },
                    VirtualClient.PKT_C_ENTER_DAILY_DUNGEON, VirtualClient.PKT_S_ENTER_DAILY_DUNGEON, "DungeonEnter");

                await Task.Delay(rng.Next(500, 1500), ct);

                await client.SendAndWaitAsync(
                    new C_ClearDailyDungeon { DungeonType = dungeonType },
                    VirtualClient.PKT_C_CLEAR_DAILY_DUNGEON, VirtualClient.PKT_S_CLEAR_DAILY_DUNGEON, "DungeonClear");
            }
            else if (roll < 50)
            {
                // 월드 이벤트 정보 (5%) — Redis/메모리 read
                await client.SendAndWaitAsync(
                    new C_WorldEventInfo { },
                    VirtualClient.PKT_C_WORLD_EVENT_INFO, VirtualClient.PKT_S_WORLD_EVENT_INFO, "WorldEventInfo");
            }
            else if (roll < 55)
            {
                // 업적 목록 (5%) — DB/캐시 read
                await client.SendAndWaitAsync(
                    new C_AchievementList { },
                    VirtualClient.PKT_C_ACHIEVEMENT_LIST, VirtualClient.PKT_S_ACHIEVEMENT_LIST, "AchievementList");
            }
            else
            {
                // 메가코프 (45%) — Info + Enter + Wait + Clear or Fail
                var megaInfoBody = await client.SendAndWaitAsync(new C_MegaCorpInfo { },
                    VirtualClient.PKT_C_MEGACORP_INFO, VirtualClient.PKT_S_MEGACORP_INFO, "MegaCorp Info");

                if (megaInfoBody == null) continue;

                var megaInfo = S_MegaCorpInfo.Parser.ParseFrom(megaInfoBody);
                maxClear = megaInfo.MaxClearedId;

                await client.SendAndWaitAsync(new C_EnterMegaCorp { StageId = maxClear + 1 },
                    VirtualClient.PKT_C_ENTER_MEGACORP, VirtualClient.PKT_S_ENTER_MEGACORP, "Enter MegaCorp");

                // 대기 0~2초 (기존 0~5초에서 단축 — 서버 부하 집중)
                await Task.Delay(rng.Next(2000), ct);

                double cpuFactor = 100.0 * cpuLevel * 1.2;
                double ramFactor = 1.0 + ramLevel * 0.1;
                double netFactor = 1.0 + netLevel * 0.05;
                long dps = (long)(cpuFactor * ramFactor * netFactor);

                // 20% 확률로 Fail (실패 경로도 측정)
                if (rng.Next(5) == 0)
                {
                    await client.SendAndWaitAsync(new C_FailMegaCorp { StageId = maxClear + 1 },
                        VirtualClient.PKT_C_FAIL_MEGACORP, VirtualClient.PKT_S_FAIL_MEGACORP, "Fail MegaCorp");
                }
                else
                {
                    await client.SendAndWaitAsync(new C_ClearMegaCorp { StageId = maxClear + 1, DamageDealt = dps * 5 },
                        VirtualClient.PKT_C_CLEAR_MEGACORP, VirtualClient.PKT_S_CLEAR_MEGACORP, "Clear MegaCorp");
                }
            }

            // 액션 사이 딜레이 200~800ms (기존 500~2000ms에서 단축)
            await Task.Delay(rng.Next(200, 801), ct);
        }
    }
}
